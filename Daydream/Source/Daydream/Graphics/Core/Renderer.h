#pragma once

#include "Base/StringID.h"
#include "RenderCommandList.h"
#include "RenderCommandQueue.h"
#include "RenderThread.h"
#include "RendererAssets.h"

#include "Daydream/Core/Window.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Core/RenderContext.h"
#include "Daydream/Graphics/Core/Swapchain.h"
#include "Daydream/Graphics/Camera/Camera.h"
#include "Daydream/Graphics/Resources/Skybox.h"
#include "Daydream/Graphics/Resources/Texture/TextureView.h"
#include "Daydream/Graphics/Pools/TexturePool/Texture2DPool.h"
#include "Daydream/Graphics/Pools/BufferPool/UploadBufferPool.h"
#include "Daydream/Graphics/Pools/BufferPool/ConstantBufferPool.h"
#include "Daydream/Graphics/Pools/BufferPool/StructuredBufferPool.h"

namespace Daydream
{
	struct Scene;
	class Renderer
	{
	public:
		static constexpr UInt32 MaxFramesInFlight = 3;
		static constexpr UInt32 MaxCommandListsInFlight = 3;


		template<typename RenderFunction>
		static void EnqueueCommand(RenderFunction&& _command)
		{
			if (useRenderThread)
			{
				// 멀티스레드
				commandQueues[recordingQueueIndex]->AddRenderCommand(Forward<RenderFunction>(_command));
			}
			else
			{
				// 싱글스레드(디버깅)용 모드
				_command();
			}
		}

		// This Commands are executed before starting layerloop
		template<typename RenderFunction>
		static void EnqueuePreFrameCommand(RenderFunction&& _command)
		{
			singleTimeCommandQueue.Enqueue(Forward<RenderFunction>(_command));
		}

		static bool Init(RendererAPIType _API); // 실패해도 Shutdown을 불러야 한다
		static void PostInit(const RendererAssets& _assets);
		static void Shutdown();

		static void WaitGPUIdle();

		static bool CreateSwapchain(DaydreamWindow& _window);
		static const Swapchain* GetSwapchain(DaydreamWindow* _window) { return windowSwapchainMap[_window].Get(); }
		static void OnSwapchainResize(DaydreamWindow* _window, UInt32 _width, UInt32 _height);
		static void SetVSync(DaydreamWindow* _window, bool _enabled); // 지금 켜져 있는지는 창의 IsVSync로 안다

		static void BeginFrame(DaydreamWindow* _window);
		static void EndFrame(DaydreamWindow* _window);
		static void BeginRendering(DaydreamWindow* _window, Color _clearColor);

		// 메인 창 말고 다른 창에도 그릴 때 쓴다. 메인 창의 BeginFrame과 EndFrame이 끝난 뒤, Submit 전에 부른다
		static void BeginFrame(Swapchain* _swapchain);
		static void EndFrame(Swapchain* _swapchain);
		static void BeginRendering(Swapchain* _swapchain, Color _clearColor);

		static void EnableRenderThread(bool _enabled);

		// 제출한 명령을 렌더 스레드가 모두 실행할 때까지 기다린다.
		// 메인 스레드가 그래픽 장치를 직접 써야 할 때만 부를 것. 렌더 스레드가 꺼져 있으면 바로 돌아온다
		static void WaitForRenderThread();
		static bool IsRenderThreadEnabled() { return useRenderThread; }

		static void BeginRendering(const RenderingInfo& _renderingInfo);
		static void EndRendering(const RenderingInfo& _renderingInfo);

		static void BindPipelineState(const GraphicsPipelineState* _pipelineState);

		//static void SetTexture2D(const String& _name, SharedPtr<Texture2D> _texture);
		//static void SetTextureCube(const String& _name, SharedPtr<TextureCube> _textureCube);
		static void BindShaderResourceView(StringID _name, const Texture* _texture);
		static void BindShaderResourceView(StringID _name, const TextureView* _textureView, const Sampler* _samplerState);
		static void BindConstantBuffer(StringID _name, const ConstantBuffer* _buffer);
		static void BindStructuredBuffer(StringID _name, const StructuredBuffer* _buffer);

		static void UpdateConstantBuffer(ConstantBuffer* _buffer, const void* _data, UInt32 _size)
		{
			Array<UInt8> dataCopy = ToArray((const UInt8*)_data, _size);

			EnqueueCommand([_buffer, data = Move(dataCopy)]()
				{
					// 렌더 스레드에서 안전하게 복사된 데이터를 사용
					_buffer->UpdateData(data.Data(), data.Size());
				});
		}

		template <typename DataType>
		static void UpdateConstantBuffer(ConstantBuffer* _buffer, const DataType& _data)
		{
			EnqueueCommand([_buffer, _data]()
				{
					_buffer->UpdateData(&_data, sizeof(DataType));
				});
		}

		static void UpdateStructuredBuffer(StructuredBuffer* _buffer, const void* _data, UInt32 _size);

		static void BindMesh(const Mesh* _mesh);
		static void BindMaterial(const Material* _material);

		static void DrawIndexed(UInt32 _indexCount);

		static void CopyBuffer(const Buffer* _src, const Buffer* _dst, UInt32 _copySize, UInt32 _srcOffset, UInt32 _dstOffset);
		static void CopyBufferToTexture2D(const Buffer* _src, const Texture2D* _dst);

		static void CopyTexture2D(const Texture2D* _src, const Texture2D* _dst);
		static void CopyTexture2DToTextureCube(const Texture2D* _srcTexture2D, const TextureCube* _dstCubemap, UInt32 _faceIndex, UInt32 _mipLevel = 0);
		static void CopyTextureCubeToTexture2D(const TextureCube* _srcCubemap, const Texture2D* _dstTexture2D, UInt32 _faceIndex, UInt32 _mipLevel = 0);

		static void TransitionTextureState(Texture* _texture,
			ResourceState _afterState,
			UInt32 _baseMip = 0,
			UInt32 _mipLevels = -1,
			UInt32 _baseLayer = 0,
			UInt32 _layerCount = -1);

		static void TransitionBufferState(Buffer * _buffer, ResourceState _afterState);

		static void GenerateMips(Texture* _texture);

		static void ExecutePreFrameCommands();

		static void Submit();


		inline static UInt32 GetCurrentLoop() { return currentLoop; }

		inline static GuiRenderer* GetGuiRenderer() { return guiRenderer.Get(); } // 연결하지 않은 API면 nullptr

		//static Renderer& Get() { return *instance; }
		inline static RendererAPIType GetAPI() { return renderDevice->GetAPI(); }
		inline static RenderDevice* GetRenderDevice() { return renderDevice.Get(); }
		inline static Skybox* GetSkybox() { return skybox.Get(); }
		inline static RenderCommandList* GetActiveCommandList() { return renderContext->GetActiveCommandList(); }
		inline static Texture2DPool* GetTexturePool() { return texturePool.Get(); }
		inline static UploadBufferPool* GetUploadBufferPool() { return uploadBufferPool.Get(); }
		inline static ConstantBufferPool* GetConstantBufferPool() { return constantBufferPool.Get(); }
		inline static StructuredBufferPool* GetStructuredBufferPool() { return structuredBufferPool.Get(); }
	private:
		Renderer() = default;
		static bool InitRenderDevice(RendererAPIType _API);

		inline static RenderContext* GetRenderContext() { return renderContext.Get(); }

		inline static UniquePtr<RenderDevice> renderDevice = nullptr;
		inline static UniquePtr<RenderContext> renderContext = nullptr;
		inline static UniquePtr<GuiRenderer> guiRenderer = nullptr;
		inline static UniquePtr<Skybox> skybox = nullptr;

		inline static UniquePtr<Texture2DPool> texturePool;
		inline static UniquePtr<UploadBufferPool> uploadBufferPool;
		inline static UniquePtr<ConstantBufferPool> constantBufferPool;
		inline static UniquePtr<StructuredBufferPool> structuredBufferPool;

		inline static Array<IResourcePool*> pools;
		////////////////////////////////////////////////////////////////// 
		// RenderThread
		////////////////////////////////////////////////////////////////// 
		inline static bool useRenderThread = true;

		inline static Queue<RenderCommand> singleTimeCommandQueue;
		inline static Array<UniquePtr<RenderCommandQueue>> commandQueues;
		//이 큐가 현재 렌더 스레드에서 사용중인지
		inline static std::atomic<bool> commandQueueBusyFlags[MaxCommandListsInFlight];
		// 렌더스레드와 충돌 방지
		inline static std::mutex commandQueueStateMutex;
		inline static std::condition_variable commandQueueStateCV;

		inline static UniquePtr<RenderThread> renderThread = nullptr;
		inline static UInt32 recordingQueueIndex = 0;
		//////////////////////////////////////////////////////////////////////////////////

		inline static UInt32 currentLoop = 0;

		inline static HashMap<DaydreamWindow*, UniquePtr<Swapchain>> windowSwapchainMap;


	};
}


