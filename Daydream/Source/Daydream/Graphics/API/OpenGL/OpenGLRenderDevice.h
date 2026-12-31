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
		virtual UniquePtr<GraphicsPipelineState> CreatePipelineState(const GraphicsPipelineStateDesc& _desc)override;
		virtual SharedPtr<Shader> CreateShader(const ShaderType& _type) override;
		virtual UniquePtr<Swapchain> CreateSwapchain(void* _osWindow, const SwapchainDesc& _desc)override;
		//virtual SharedPtr<Texture2D> CreateEmptyTexture2D(const TextureDesc& _desc) override;
		//virtual SharedPtr<Texture2D> CreateTexture2D(const void* _imageData, const TextureDesc& _desc)override;
		//virtual SharedPtr<TextureCube> CreateTextureCube(Array<const void*>& _imagePixels, const TextureDesc& _desc)override;
		//virtual SharedPtr<TextureCube> CreateTextureCube(const Array<SharedPtr<Texture2D>>& _textures, const TextureDesc& _desc) override;
		//virtual SharedPtr<TextureCube> CreateEmptyTextureCube(const TextureDesc& _desc) override;
		virtual UniquePtr<Sampler> CreateSampler(const SamplerDesc& _desc) override;
		virtual UniquePtr<GuiRenderer> CreateGuiRenderer() override;

		//virtual void CopyTexture2D(SharedPtr<Texture2D> _src, SharedPtr<Texture2D> _dst) override;
		//virtual void CopyTextureToCubemapFace(TextureCube* _dstCubemap, UInt32 _faceIndex, Texture2D* _srcTexture2D, UInt32 _mipLevel = 0) override;

		String GetVersion() const { return version; }

		Platform::GLContext* GetGLContext() const { return glContext; }
		// 렌더 스레드가 glContext를 쓰는 동안 현재 스레드에서 리소스를 만들 수 있게, 공유 컨텍스트로 바꿔 붙인다
		bool SwitchToSharedContext(); // 공유 컨텍스트를 만들지 못하면 붙어 있던 것을 그대로 두고 false
	protected:

	private:
		Platform::GLContext* glContext = nullptr; // 모든 창을 이 컨텍스트 하나로 그린다
		Platform::GLContext* sharedContext = nullptr;

		String version = "#version 450";
	};
}
