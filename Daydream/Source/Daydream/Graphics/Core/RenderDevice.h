#pragma once

#include "Daydream/Enum/RendererEnums.h"
#include "Daydream/ImGui/ImGuiRenderer.h"
#include "Daydream/Gui/GuiRenderer.h"

namespace Daydream
{
	struct SwapchainDesc;
	struct RenderPassDesc;
	struct FramebufferDesc;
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
	class Framebuffer;
	class GraphicsPipelineState;
	class Shader;
	class Swapchain;
	class Texture;
	class Texture2D;
	class TextureCube;
	class Sampler;
	class ImGuiRenderer;
	class VertexArray;
	class BufferLayout;
	class Material;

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
		virtual ~RenderDevice() {};

		virtual bool Init() = 0; // 실패하면 이유를 로그에 남기고 false. 그 뒤에는 지우는 것만 할 수 있다
		virtual void Shutdown() = 0;

		virtual void WaitIdle() {};


		virtual UniquePtr<RenderContext> CreateContext() = 0;
		virtual SharedPtr<RenderCommandList> CreateRenderCommandList() = 0;
		virtual UniquePtr<GPUBuffer> CreateGPUBuffer(const BufferDesc& _desc) = 0;
		virtual UniquePtr<GPUTexture> CreateGPUTexture(const TextureDesc& _desc) = 0;
		virtual UniquePtr<TextureView> CreateTextureView(Texture* _texture, const TextureViewDesc& _desc) = 0;
		//virtual SharedPtr<VertexBuffer> CreateDynamicVertexBuffer(UInt32 _size, UInt32 _stride, UInt32 _initialDataSize = 0, const void* _initialData = nullptr);
		//virtual SharedPtr<VertexBuffer> CreateStaticVertexBuffer(UInt32 _size, UInt32 _stride, const void* _initialData);
		//virtual SharedPtr<IndexBuffer> CreateIndexBuffer(const UInt32* _indices, UInt32 _count);
		//virtual SharedPtr<ConstantBuffer> CreateConstantBuffer(UInt32 _size);
		//virtual SharedPtr<RenderPass> CreateRenderPass(const RenderPassDesc& _desc) = 0;
		//virtual SharedPtr<Framebuffer> CreateFramebuffer(SharedPtr<RenderPass> _renderPass, const FramebufferDesc& _desc) = 0;
		virtual UniquePtr<GraphicsPipelineState> CreatePipelineState(const GraphicsPipelineStateDesc& _desc) = 0;
		virtual SharedPtr<Shader> CreateShader(const ShaderType& _type) = 0;
		// _osWindow는 OS의 창 핸들 (Windows에서는 HWND)
		// 실패하면 이유를 로그에 남기고 nullptr을 돌려준다
		virtual UniquePtr<Swapchain> CreateSwapchain(void* _osWindow, const SwapchainDesc& _desc) = 0;
		//virtual SharedPtr<Texture2D> CreateEmptyTexture2D(const TextureDesc& _desc) = 0;
		//virtual SharedPtr<Texture2D> CreateTexture2D(const void* _imageData, const TextureDesc& _desc)  = 0;
		//virtual SharedPtr<TextureCube> CreateTextureCube(Array<const void*>& _imagePixels, const TextureDesc& _desc) = 0;
		//virtual SharedPtr<TextureCube> CreateTextureCube(const Array<SharedPtr<Texture2D>>& _textures, const TextureDesc& _desc) { return nullptr; };
		//virtual SharedPtr<TextureCube> CreateEmptyTextureCube(const TextureDesc& _desc) = 0;
		virtual UniquePtr<Sampler> CreateSampler(const SamplerDesc& _desc) = 0;
		virtual UniquePtr<ImGuiRenderer> CreateImGuiRenderer() = 0;
		virtual UniquePtr<GuiRenderer> CreateGuiRenderer() = 0;

		virtual UInt32 GetAlignedRowPitch(UInt32 _width, RenderFormat _format) const;

		inline const RendererAPIInfo& GetAPIInfo() { return info; }

		inline RendererAPIType GetAPI() const { return API; }

		static UniquePtr<RenderDevice> Create(RendererAPIType _API);
	protected:
		RendererAPIType API = RendererAPIType::None;
		RendererAPIInfo info;
	};
}
