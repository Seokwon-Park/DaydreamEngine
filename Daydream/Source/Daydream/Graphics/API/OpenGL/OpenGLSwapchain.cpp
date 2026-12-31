#include "DaydreamPCH.h"
#include "OpenGLSwapchain.h"
#include "OpenGLRenderDevice.h"
#include "OpenGLUtility.h"

#include "Daydream/Core/Platform.h"

#include "glad/glad.h"


namespace Daydream
{
	OpenGLSwapchain::OpenGLSwapchain(OpenGLRenderDevice* _device, void* _osWindow, const SwapchainDesc& _desc)
		:Swapchain(_desc)
	{
		desc = _desc;
		device = _device;

		// 렌더 스레드를 켠 뒤에 만들면 이 스레드에는 공유 컨텍스트가 붙어 있다. 프레임버퍼는 공유되지 않으므로 잠시 장치의 것으로 바꾼다
		Platform::GLContext* previousContext = Platform::GetCurrentGLContext();
		Platform::GLSurface* previousSurface = Platform::GetCurrentGLSurface();

		surface = Platform::CreateGLSurface(_osWindow);
		if (surface == nullptr)
		{
			return; // 이유는 CreateGLSurface가 로그에 남겼다
		}
		Platform::MakeGLContextCurrent(device->GetGLContext(), surface);

		glCreateFramebuffers(1, &blitFBO);

		CreateBackBufferView();

		if (previousContext != nullptr && previousContext != device->GetGLContext())
		{
			Platform::MakeGLContextCurrent(previousContext, previousSurface);
		}
	}

	OpenGLSwapchain::~OpenGLSwapchain()
	{
		Platform::DestroyGLSurface(surface);
	}
	void OpenGLSwapchain::SetVSync(bool _enabled)
	{
		desc.isVSync = _enabled;
		isVSyncChanged = true;
	}

	void OpenGLSwapchain::Present()
	{
		//glBindFramebuffer(GL_FRAMEBUFFER, 0);

		Platform::SwapGLBuffers(surface);
	}

	void OpenGLSwapchain::BeginFrame()
	{
		previousContext = Platform::GetCurrentGLContext();
		previousSurface = Platform::GetCurrentGLSurface();
		if (Platform::GetCurrentGLContext() != device->GetGLContext() || Platform::GetCurrentGLSurface() != surface)
		{
			Platform::MakeGLContextCurrent(device->GetGLContext(), surface);
		}

		// 현재 컨텍스트의 창에만 적용되므로, 이 창을 그리는 스레드에서 컨텍스트를 잡은 뒤에 넘긴다
		if (isVSyncChanged)
		{
			Platform::SetGLSwapInterval(desc.isVSync ? 1 : 0);
			isVSyncChanged = false;
		}

		if(isSwapchainResized)
		{
			if (!CreateBackBufferView())
			{
				Platform::MakeGLContextCurrent(previousContext, previousSurface);
				device->ReportLost("the picture of the window could not be created");
				return;
			}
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

		// 렌더 스레드에는 원래 없었으므로 떼어 낸다. 렌더 스레드를 끄면 메인 스레드가 다음 프레임의 리소스를 만들 수 있게 남는다
		Platform::MakeGLContextCurrent(previousContext, previousSurface);
	}

	bool OpenGLSwapchain::CreateBackBufferView()
	{
		GraphicsUtility::OpenGL::ClearErrors();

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

		backBufferRTV = MakeShared<OpenGLTextureView>(device, backBufferTexture.Get(), viewDesc);

		glNamedFramebufferTexture(blitFBO, GL_COLOR_ATTACHMENT0, backBufferRTV->GetTextureViewID(), 0);

		if (const GLenum error = glGetError(); error != GL_NO_ERROR)
		{
			device->ReportCreateFailure(textureDesc, GraphicsUtility::OpenGL::DescribeError(error));
			backBufferRTV = nullptr;
			backBufferTexture = nullptr;
			return false;
		}
		return true;
	}
}
