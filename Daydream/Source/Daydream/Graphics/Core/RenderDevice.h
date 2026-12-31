#pragma once

#include "Base/Container/HashSet.h"
#include "Base/Threading/Mutex.h"
#include "Daydream/Enum/RendererEnums.h"
#include "Daydream/Gui/GuiRenderer.h"

namespace Daydream
{
	struct SwapchainDesc;
	struct GraphicsPipelineStateDesc;
	struct BufferDesc;
	struct TextureDesc;
	struct TextureViewDesc;
	struct SamplerDesc;
	struct ShaderResourceViewDesc;
	class RenderContext;

	//////////////////////   Buffer   ///////////////////////
	class GPUBuffer;
	//////////////////////////////////////////////////////////

	//////////////////////   Texture   ///////////////////////
	class GPUTexture;
	class TextureView;
	//////////////////////////////////////////////////////////

	class RenderGraphPass;
	class GraphicsPipelineState;
	class Shader;
	class Swapchain;
	class Texture;
	class Texture2D;
	class TextureCube;
	class Sampler;
	class VertexArray;
	class BufferLayout;
	class Material;
	class PipelineStateCache;
	class SamplerCache;
	class DeletionQueue;
	class UploadQueue;

	struct RendererAPIInfo
	{
		String APIName;
		String vendor;
		String physicalDeviceInfo;
		String version;
	};

	class RenderDevice
	{
	public:
		RenderDevice();
		virtual ~RenderDevice();

		virtual bool Init() = 0; // 실패하면 이유를 로그에 남기고 false. 그 뒤에는 지우는 것만 할 수 있다
		virtual void Shutdown() = 0;

		virtual void WaitIdle() {};


		virtual UniquePtr<RenderContext> CreateContext() = 0;
		virtual SharedPtr<RenderCommandList> CreateRenderCommandList() = 0;
		// 아래의 것들은 GPU 메모리가 모자라는 등의 이유로 만들지 못할 수 있다. 그때는 이유를 로그에 남기고 nullptr을 돌려준다
		virtual UniquePtr<GPUBuffer> CreateGPUBuffer(const BufferDesc& _desc) = 0;
		virtual UniquePtr<GPUTexture> CreateGPUTexture(const TextureDesc& _desc) = 0;
		virtual UniquePtr<TextureView> CreateTextureView(Texture* _texture, const TextureViewDesc& _desc) = 0;
		virtual UniquePtr<GraphicsPipelineState> CreatePipelineState(const GraphicsPipelineStateDesc& _desc) = 0;
		virtual SharedPtr<Shader> CreateShader(const ShaderType& _type) = 0;
		// _osWindow는 OS의 창 핸들 (Windows에서는 HWND). 렌더 스레드가 켜져 있으면 Renderer::WaitForRenderThread 뒤에 부른다
		// 실패하면 이유를 로그에 남기고 nullptr을 돌려준다
		virtual UniquePtr<Swapchain> CreateSwapchain(void* _osWindow, const SwapchainDesc& _desc) = 0;
		//virtual SharedPtr<Texture2D> CreateEmptyTexture2D(const TextureDesc& _desc) = 0;
		//virtual SharedPtr<Texture2D> CreateTexture2D(const void* _imageData, const TextureDesc& _desc)  = 0;
		//virtual SharedPtr<TextureCube> CreateTextureCube(Array<const void*>& _imagePixels, const TextureDesc& _desc) = 0;
		//virtual SharedPtr<TextureCube> CreateTextureCube(const Array<SharedPtr<Texture2D>>& _textures, const TextureDesc& _desc) { return nullptr; };
		//virtual SharedPtr<TextureCube> CreateEmptyTextureCube(const TextureDesc& _desc) = 0;
		virtual UniquePtr<Sampler> CreateSampler(const SamplerDesc& _desc) = 0;
		virtual UniquePtr<GuiRenderer> CreateGuiRenderer() = 0;

		// 같은 설정으로 만든 것이 있으면 그것을 돌려주고, 없으면 만들어서 보관한다. 돌려준 것은 장치의 것이므로 지우지 않는다
		GraphicsPipelineState* RequestPipelineState(const GraphicsPipelineStateDesc& _desc); // 만들지 못했으면 nullptr
		Sampler* RequestSampler(const SamplerDesc& _desc); // 만들지 못했으면 nullptr

		// 실패한 이유를 로그에 남긴다. 그리기는 매 프레임 다시 시도하므로 같은 내용은 한 번만 남긴다. 어느 스레드에서나 부를 수 있다
		void ReportFailure(const String& _message);
		void ReportCreateFailure(const BufferDesc& _desc, const String& _reason);
		void ReportCreateFailure(const TextureDesc& _desc, const String& _reason);
		void ReportCreateFailure(const TextureViewDesc& _desc, const String& _reason);
		void ReportCreateFailure(const GraphicsPipelineStateDesc& _desc, const String& _reason);

		// 드라이버가 GPU를 다시 시작한 것처럼, 이 장치로는 더 그릴 수 없을 때 부른다. 어느 스레드에서나 부를 수 있다.
		// 그 뒤의 렌더 명령은 실행하지 않고 버리며, Engine::BeginFrame이 false를 돌려준다
		void ReportLost(const String& _reason);
		bool IsLost() const { return isLost; }

		// 버퍼와 텍스처를 만들 때 넣은 데이터를 모아 두는 곳
		UploadQueue& GetUploadQueue() { return *uploadQueue; }
		// GPU가 다 쓸 때까지 삭제를 미뤄 두는 곳
		DeletionQueue& GetDeletionQueue() { return *deletionQueue; }

		// 메인 스레드가 지금부터 기록할 프레임 번호. 다 쓴 것을 언제 지우거나 다시 쓸지 정하는 데 쓴다
		void SetRecordingFrame(UInt32 _frame);

		// 보관한 것을 모두 지운다. API별 장치가 살아 있어야 지울 수 있으므로 장치를 지우기 전에 부른다
		void ClearCaches();

		virtual UInt32 GetAlignedRowPitch(UInt32 _width, RenderFormat _format) const;

		inline const RendererAPIInfo& GetAPIInfo() { return info; }

		inline RendererAPIType GetAPI() const { return API; }

		static UniquePtr<RenderDevice> Create(RendererAPIType _API);
	protected:
		RendererAPIType API = RendererAPIType::None;
		RendererAPIInfo info;
	private:
		UniquePtr<DeletionQueue> deletionQueue; // 아래의 것들이 가진 버퍼가 여기로 오므로 가장 오래 남는다
		UniquePtr<PipelineStateCache> pipelineStateCache;
		UniquePtr<SamplerCache> samplerCache;
		UniquePtr<UploadQueue> uploadQueue;

		Mutex reportMutex;
		HashSet<String> reportedFailures;
		std::atomic<bool> isLost = false;
	};
}
