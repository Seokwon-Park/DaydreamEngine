#include "DaydreamPCH.h"
#include "ImGuiRenderer.h"
#include "Daydream/Core/Application.h"

#include "imgui.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "backends/imgui_impl_glfw.h"

#include "GLFW/glfw3.h"

namespace Daydream
{
	void ImGuiRenderer::Init(DaydreamWindow* _window)
	{
		if (mainWindow != nullptr)
		{
			DAYDREAM_CORE_WARN("You Already Initialized Imgui Renderer!");
			return;
		}
		mainWindow = _window;
		GLFWwindow* window = (GLFWwindow*)_window->GetNativeWindow();
		switch (Renderer::GetAPI())
		{
		case RendererAPIType::None:
			DAYDREAM_CORE_ERROR("None API is not supported");
			break;
		case RendererAPIType::OpenGL:
			// 컨텍스트를 GLFW가 만들지 않으므로 InitForOpenGL을 쓰지 않는다
			ImGui_ImplGlfw_InitForOther(window, true);
			break;
		case RendererAPIType::DirectX11:
			ImGui_ImplGlfw_InitForOther(window, true);
			break;
		case RendererAPIType::DirectX12:
			ImGui_ImplGlfw_InitForOther(window, true);
			break;
		case RendererAPIType::Vulkan:
			ImGui_ImplGlfw_InitForVulkan(window, true);
			break;
		case RendererAPIType::Metal:
			ImGui_ImplGlfw_InitForOther(window, true);
			break;
		default:
			break;
		}
	}

	void ImGuiRenderer::Shutdown()
	{
		ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();
	}

	void ImGuiRenderer::NewFrame()
	{
		ImGui_ImplGlfw_NewFrame();
	}

	void ImGuiRenderer::RenderDrawData(RenderCommandList* _activeCommandList, ImDrawData* _drawData)
	{
		if (_drawData == nullptr)
		{
			return;
		}
	}		
}