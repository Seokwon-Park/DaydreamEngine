#pragma once

#include "Daydream/Graphics/Core/Swapchain.h"
#include "OpenGLTextureView.h"


namespace Daydream
{
	namespace Platform { struct GLSurface; }
	class OpenGLRenderDevice;

	class OpenGLSwapchain : public Swapchain
	{
	public:
		OpenGLSwapchain(OpenGLRenderDevice* _device, const DaydreamWindow& _window, const SwapchainDesc& _desc);
		virtual ~OpenGLSwapchain() override;

		virtual void SetVSync(bool _enabled) override;
		virtual void Present() override;
		//virtual void ResizeSwapchain(UInt32 _width, UInt32 _height) override;

		virtual void BeginFrame() override;
		virtual void EndFrame() override;

		virtual TextureView* GetCurrentRenderTargetView() const { return backBufferRTV.Get(); };
		virtual RenderCommandList* GetCurrentCommandList() const { return nullptr; };

	private:
		void CreateBackBufferView();

		OpenGLRenderDevice* device;
		Platform::GLSurface* surface = nullptr;

		UInt32 blitFBO;
		SharedPtr<OpenGLGPUTexture> backBufferTexture;
		SharedPtr<OpenGLTextureView> backBufferRTV;

	};
}