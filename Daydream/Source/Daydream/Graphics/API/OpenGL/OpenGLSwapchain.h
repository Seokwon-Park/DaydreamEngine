#pragma once

#include "Daydream/Graphics/Core/Swapchain.h"
#include "OpenGLTextureView.h"


namespace Daydream
{
	namespace Platform { struct GLContext; struct GLSurface; }
	class OpenGLRenderDevice;

	class OpenGLSwapchain : public Swapchain
	{
	public:
		OpenGLSwapchain(OpenGLRenderDevice* _device, void* _osWindow, const SwapchainDesc& _desc);
		virtual ~OpenGLSwapchain() override;

		bool IsValid() const { return backBufferRTV != nullptr; } // 생성자가 마지막으로 만드는 것

		virtual void SetVSync(bool _enabled) override;
		virtual void Present() override;
		//virtual void ResizeSwapchain(UInt32 _width, UInt32 _height) override;

		virtual void BeginFrame() override;
		virtual void EndFrame() override;

		virtual TextureView* GetCurrentRenderTargetView() const { return backBufferRTV.Get(); };
		virtual GPUTexture* GetCurrentTexture() const override { return backBufferTexture.Get(); }
		virtual bool IsBottomUp() const override { return true; }
		virtual RenderCommandList* GetCurrentCommandList() const { return nullptr; };

	private:
		bool CreateBackBufferView();

		OpenGLRenderDevice* device;
		Platform::GLSurface* surface = nullptr;
		// BeginFrame 전에 스레드에 붙어 있던 것. EndFrame에서 돌려놓는다
		Platform::GLContext* previousContext = nullptr;
		Platform::GLSurface* previousSurface = nullptr;

		UInt32 blitFBO;
		SharedPtr<OpenGLGPUTexture> backBufferTexture;
		SharedPtr<OpenGLTextureView> backBufferRTV;

		// 드라이버 기본값은 켜짐이라, 꺼짐으로 만든 창도 첫 프레임에 한 번은 넘겨야 한다
		bool isVSyncChanged = true;
	};
}