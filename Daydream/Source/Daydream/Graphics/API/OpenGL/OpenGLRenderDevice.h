#pragma once
#include "Daydream/Graphics/Core/RenderDevice.h"
//#include "glad/glad.h"

namespace Daydream
{
	namespace Platform { struct GLContext; }

	class OpenGLRenderDevice: public RenderDevice
	{
	public:
		OpenGLRenderDevice();
		~OpenGLRenderDevice() override;

		virtual bool Init() override;
		virtual void Shutdown() override;

		virtual UniquePtr<RenderContext> CreateContext() override;
		virtual SharedPtr<RenderCommandList> CreateRenderCommandList() override;
		virtual UniquePtr<GPUBuffer> CreateGPUBuffer(const BufferDesc& _desc) override;
		virtual UniquePtr<GPUTexture> CreateGPUTexture(const TextureDesc & _desc) override;
		virtual UniquePtr<TextureView> CreateTextureView(Texture* _texture, const TextureViewDesc& _desc) override;
		//virtual SharedPtr<VertexBuffer> CreateDynamicVertexBuffer(UInt32 _size, UInt32 _stride, UInt32 _initialDataSize = 0, const void* _initialData = nullptr) override;
		//virtual SharedPtr<VertexBuffer> CreateStaticVertexBuffer(UInt32 _size, UInt32 _stride, const void* _initialData) override;
		//virtual SharedPtr<IndexBuffer> CreateIndexBuffer(const UInt32 * _indices, UInt32 _count) override;
		//virtual SharedPtr<ConstantBuffer> CreateConstantBuffer(UInt32 _size) override;
		//virtual SharedPtr<RenderPass> CreateRenderPass(const RenderPassDesc& _desc) override;
		//virtual SharedPtr<Framebuffer> CreateFramebuffer(SharedPtr<RenderPass> _renderPass, const FramebufferDesc & _desc) override;
		virtual UniquePtr<GraphicsPipelineState> CreatePipelineState(const GraphicsPipelineStateDesc& _desc)override;
		virtual SharedPtr<Shader> CreateShader(const ShaderType& _type) override;
		virtual UniquePtr<Swapchain> CreateSwapchain(const DaydreamWindow& _window, const SwapchainDesc& _desc)override;
		//virtual SharedPtr<Texture2D> CreateEmptyTexture2D(const TextureDesc& _desc) override;
		//virtual SharedPtr<Texture2D> CreateTexture2D(const void* _imageData, const TextureDesc& _desc)override;
		//virtual SharedPtr<TextureCube> CreateTextureCube(Array<const void*>& _imagePixels, const TextureDesc& _desc)override;
		//virtual SharedPtr<TextureCube> CreateTextureCube(const Array<SharedPtr<Texture2D>>& _textures, const TextureDesc& _desc) override;
		//virtual SharedPtr<TextureCube> CreateEmptyTextureCube(const TextureDesc& _desc) override;
		virtual UniquePtr<Sampler> CreateSampler(const SamplerDesc& _desc) override;
		virtual UniquePtr<ImGuiRenderer> CreateImGuiRenderer() override;
		virtual UniquePtr<GuiRenderer> CreateGuiRenderer() override;

		//virtual void CopyTexture2D(SharedPtr<Texture2D> _src, SharedPtr<Texture2D> _dst) override;
		//virtual void CopyTextureToCubemapFace(TextureCube* _dstCubemap, UInt32 _faceIndex, Texture2D* _srcTexture2D, UInt32 _mipLevel = 0) override;

		String GetVersion() const { return version; }

		Platform::GLContext* GetGLContext() const { return glContext; }
		// 렌더 스레드가 glContext를 쓰는 동안 현재 스레드에서 리소스를 만들 수 있게, 공유 컨텍스트로 바꿔 붙인다
		void SwitchToSharedContext();
	protected:

	private:
		Platform::GLContext* glContext = nullptr; // 모든 창을 이 컨텍스트 하나로 그린다
		Platform::GLContext* sharedContext = nullptr;

		String version = "#version 450";
	};
}
