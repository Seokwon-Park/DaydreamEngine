#include "DaydreamPCH.h"
#include "OpenGLSwapchain.h"
#include "OpenGLRenderDevice.h"

#include "Daydream/Core/Platform.h"
#include "Daydream/Core/Window.h"

#include "glad/glad.h"


namespace Daydream
{
	OpenGLSwapchain::OpenGLSwapchain(OpenGLRenderDevice* _device, const DaydreamWindow& _window, const SwapchainDesc& _desc)
		:Swapchain(_desc)
	{
		desc = _desc;
		device = _device;

		surface = Platform::CreateGLSurface(_window.GetOSWindow());
		DAYDREAM_CORE_ASSERT(surface, "Could not create OpenGL surface!");
		Platform::MakeGLContextCurrent(device->GetGLContext(), surface);

		glCreateFramebuffers(1, &blitFBO);

		CreateBackBufferView();
	}

	OpenGLSwapchain::~OpenGLSwapchain()
	{
		Platform::DestroyGLSurface(surface);
	}
	void OpenGLSwapchain::SetVSync(bool _enabled)
	{
		Platform::SetGLSwapInterval(desc.isVSync);
	}

	void OpenGLSwapchain::Present()
	{
		//glBindFramebuffer(GL_FRAMEBUFFER, 0);

		Platform::SwapGLBuffers(surface);
	}

	void OpenGLSwapchain::BeginFrame()
	{
		if (Platform::GetCurrentGLContext() != device->GetGLContext() || Platform::GetCurrentGLSurface() != surface)
		{
			Platform::MakeGLContextCurrent(device->GetGLContext(), surface);
		}

		if(isSwapchainResized)
		{
			CreateBackBufferView();
			isSwapchainResized = false;
		}
	}
	void OpenGLSwapchain::EndFrame()
	{
		glBlitNamedFramebuffer(
			blitFBO, 0,
			0, 0, desc.width, desc.height,
			0, 0, desc.width, desc.height,
			GL_COLOR_BUFFER_BIT,
			GL_NEAREST
		);

		Platform::MakeGLContextCurrent(nullptr);
	}

	void OpenGLSwapchain::CreateBackBufferView()
	{
		TextureDesc textureDesc{};
		textureDesc.width = desc.width;
		textureDesc.height = desc.height;
		textureDesc.mipLevels = 1;
		textureDesc.sampleCount = 1;
		textureDesc.format = desc.format;
		textureDesc.textureUsage = TextureUsage::RenderTarget;
		textureDesc.type = TextureType::Texture2D;

		backBufferTexture = MakeShared<OpenGLGPUTexture>(textureDesc);

		TextureViewDesc viewDesc;
		viewDesc.format = desc.format;
		viewDesc.type = TextureViewType::RenderTarget;

		backBufferRTV = MakeShared<OpenGLTextureView>(backBufferTexture.Get(), viewDesc);

		glNamedFramebufferTexture(blitFBO, GL_COLOR_ATTACHMENT0, backBufferRTV->GetTextureViewID(), 0);
	}
}
