#include "DaydreamPCH.h"
#include "OpenGLImGuiRenderer.h"

#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"

#include "Daydream/Core/Platform.h"

namespace Daydream
{
	namespace
	{
		// 메인 창 밖으로 끌어낸 패널은 저마다 OS 창이다. 창은 ImGui의 GLFW 백엔드가 만들고,
		// 그 창에 OpenGL로 그리는 일은 여기서 맡는다. ImGui를 걷어 낼 때 함께 지운다.
		OpenGLRenderDevice* viewportDevice = nullptr;
		void (*renderViewport)(ImGuiViewport*, void*) = nullptr;

		// 패널 창에 그리는 동안만 컨텍스트를 옮겨 붙였다가 되돌린다
		class ViewportScope
		{
		public:
			ViewportScope(ImGuiViewport* _viewport)
				: previousContext(Platform::GetCurrentGLContext()), previousSurface(Platform::GetCurrentGLSurface())
			{
				// 렌더 스레드를 켜면 장치의 컨텍스트는 그쪽에서 쓰므로 이 스레드에 붙은 공유 컨텍스트로 그린다.
				// 끄면 프레임이 끝난 뒤 붙어 있는 것이 없으므로 장치의 컨텍스트로 그린다
				Platform::GLContext* context = previousContext != nullptr ? previousContext : viewportDevice->GetGLContext();
				Platform::MakeGLContextCurrent(context, static_cast<Platform::GLSurface*>(_viewport->RendererUserData));
			}
			~ViewportScope()
			{
				Platform::MakeGLContextCurrent(previousContext, previousSurface);
			}

		private:
			Platform::GLContext* previousContext;
			Platform::GLSurface* previousSurface;
		};

		void CreateViewportSurface(ImGuiViewport* _viewport)
		{
			_viewport->RendererUserData = Platform::CreateGLSurface(_viewport->PlatformHandleRaw);
			DAYDREAM_CORE_ASSERT(_viewport->RendererUserData, "Could not create OpenGL surface for ImGui viewport!");

			ViewportScope scope(_viewport);
			Platform::SetGLSwapInterval(0); // 패널마다 수직 동기화를 기다리지 않는다
		}

		void DestroyViewportSurface(ImGuiViewport* _viewport)
		{
			Platform::DestroyGLSurface(static_cast<Platform::GLSurface*>(_viewport->RendererUserData));
			_viewport->RendererUserData = nullptr;
		}

		void RenderViewport(ImGuiViewport* _viewport, void* _renderArg)
		{
			ViewportScope scope(_viewport);
			renderViewport(_viewport, _renderArg);
		}

		void SwapViewportBuffers(ImGuiViewport* _viewport, void*)
		{
			Platform::SwapGLBuffers(static_cast<Platform::GLSurface*>(_viewport->RendererUserData));
		}
	}

	OpenGLImGuiRenderer::OpenGLImGuiRenderer(OpenGLRenderDevice* _device)
	{
		device = _device;
	}

	void OpenGLImGuiRenderer::Init(DaydreamWindow* _window)
	{
		ImGuiRenderer::Init(_window);
		ImGui_ImplOpenGL3_Init(device->GetVersion().c_str());
		//ImGui_ImplOpenGL3_CreateDeviceObjects();

		viewportDevice = device;

		ImGuiPlatformIO& platformIO = ImGui::GetPlatformIO();
		renderViewport = platformIO.Renderer_RenderWindow;
		platformIO.Renderer_CreateWindow = CreateViewportSurface;
		platformIO.Renderer_DestroyWindow = DestroyViewportSurface;
		platformIO.Renderer_RenderWindow = RenderViewport;
		platformIO.Renderer_SwapBuffers = SwapViewportBuffers;
	}

	void OpenGLImGuiRenderer::Shutdown()
	{
		ImGui_ImplOpenGL3_Shutdown();
		ImGuiRenderer::Shutdown();
	}

	void OpenGLImGuiRenderer::NewFrame()
	{
		ImGui_ImplOpenGL3_NewFrame();
		ImGuiRenderer::NewFrame();
	}

	void OpenGLImGuiRenderer::RenderDrawData(RenderCommandList* _activeCommandList, ImDrawData* _drawData)
	{
		ImGuiRenderer::RenderDrawData(_activeCommandList, _drawData);
		ImGui_ImplOpenGL3_RenderDrawData(_drawData);
	}
}
