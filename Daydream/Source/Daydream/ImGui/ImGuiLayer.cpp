#include "DaydreamPCH.h"
#include "ImGuiLayer.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "ImGuizmo.h"
#include "backends/imgui_impl_glfw.h"

#include <GLFW/glfw3.h>

#include "Daydream/Core/Application.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	namespace
	{
		ImDrawData* CloneDrawData(const ::ImDrawData* _srcDrawData)
		{
			if (_srcDrawData == nullptr)
			{
				return nullptr;
			}

			::ImDrawData* clonedDrawData = IM_NEW(ImDrawData)(*_srcDrawData);
			clonedDrawData->CmdLists = ImVector<ImDrawList*>();
			clonedDrawData->CmdLists.reserve(_srcDrawData->CmdListsCount);
			for (int i = 0; i < _srcDrawData->CmdListsCount; ++i)
			{
				clonedDrawData->CmdLists.push_back(_srcDrawData->CmdLists[i]->CloneOutput());
			}
			clonedDrawData->CmdListsCount = clonedDrawData->CmdLists.Size;

			return clonedDrawData;
		}


		void DestroyClonedDrawData(ImDrawData* _drawData)
		{
			if (_drawData == nullptr)
			{
				return;
			}

			for (int i = 0; i < _drawData->CmdListsCount; ++i)
			{
				IM_DELETE(_drawData->CmdLists[i]);
			}
			//IM_FREE(_drawData->CmdLists.Data);
			IM_DELETE(_drawData);
		}

		// 만들거나 고치거나 지워야 할 텍스처가 있는지. 처음 보는 글자가 나올 때만 생긴다
		bool HasPendingTextures(const ImDrawData* _drawData)
		{
			for (const ImTextureData* texture : *_drawData->Textures)
			{
				if (texture->Status != ImTextureStatus_OK && texture->Status != ImTextureStatus_Destroyed) return true;
			}
			return false;
		}

		// 메인 창 밖으로 끌어낸 패널이 있는지. 이번에 만들 창과 지울 창도 포함한다
		bool HasDetachedWindows()
		{
			if (ImGui::GetPlatformIO().Viewports.Size > 1) return true;

			const ImGuiContext& context = *ImGui::GetCurrentContext();
			for (int i = 1; i < context.Viewports.Size; i++)
			{
				if (context.Viewports[i]->PlatformWindowCreated) return true;
			}
			return false;
		}
	}

	ImGuiLayer::ImGuiLayer()
		: Layer("ImGuiLayer")
	{
	}

	ImGuiLayer::~ImGuiLayer()
	{
	}

	void ImGuiLayer::OnAttach()
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();

		ImGuiIO& io = ImGui::GetIO(); (void)io;
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

		ImFont* font1 = io.Fonts->AddFontFromFileTTF("Asset/Font/NotoSansKR-Regular.ttf", 20.0f);
		io.FontDefault = font1;

		//if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
		//{
		//	ImGui::UpdatePlatformWindows();
		//	ImGui::RenderPlatformWindowsDefault();
		//}

		SetDarkThemeColors();

		Renderer::GetImGuiRenderer()->Init(&Application::GetInstance().GetMainWindow());

		//ImGui_ImplGlfw_InitForOpenGL(window, true);
		//ImGui_ImplOpenGL3_Init("#version 410");
	}
	void ImGuiLayer::OnDetach()
	{
	}
	void ImGuiLayer::OnEvent(Event& _event)
	{
		if (isBlockEvents)
		{
			ImGuiIO& io = ImGui::GetIO();
			_event.handled |= _event.IsInCategory(EventCategoryMouse) & io.WantCaptureMouse;
			_event.handled |= _event.IsInCategory(EventCategoryKeyboard) & io.WantCaptureKeyboard;
		}
	}
	void ImGuiLayer::BeginImGui()
	{
		Renderer::GetImGuiRenderer()->NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
		ImGuizmo::BeginFrame();
		if (shouldReleaseFocus)
		{
			ImGui::SetWindowFocus(nullptr);
			shouldReleaseFocus = false;
		}
	}

	void ImGuiLayer::SetMouseEnabled(bool _enabled)
	{
		constexpr ImGuiConfigFlags mouseFlags = ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange;
		ImGuiIO& io = ImGui::GetIO();
		io.ConfigFlags = _enabled ? (io.ConfigFlags & ~mouseFlags) : (io.ConfigFlags | mouseFlags);
	}

	bool ImGuiLayer::WantsTextInput() const
	{
		return ImGui::GetIO().WantTextInput;
	}

	void ImGuiLayer::EndImGui()
	{
		ImGuiIO& io = ImGui::GetIO();
		//Application& app = Application::GetInstance();
		//io.DisplaySize = ImVec2(static_cast<Float32>(app.GetMainWindow().GetWidth()), static_cast<Float32>(app.GetMainWindow().GetHeight()));

		ImGui::Render();
		clonedDrawData = CloneDrawData(ImGui::GetDrawData());

		// 텍스처 목록은 복사본이 아니라 ImGui가 다음 프레임에 고치는 원본이다. 처리할 것이 없으면 렌더 스레드가 보지 않게 한다
		hasPendingTextures = HasPendingTextures(clonedDrawData);
		if (!hasPendingTextures)
		{
			clonedDrawData->Textures = nullptr;
		}
	}

	void ImGuiLayer::RenderImGui()
	{
		const Swapchain* swapchain = Renderer::GetSwapchain(Application::GetInstance().GetMainWindowPtr());
		Renderer::EnqueueCommand([clonedDrawData = std::exchange(clonedDrawData, nullptr), swapchain]() {
			// UI를 만든 뒤에 창이 작아졌으면 화면 밖으로 나가는 부분을 잘라 낸다
			clonedDrawData->DisplaySize.x = std::min(clonedDrawData->DisplaySize.x, swapchain->GetWidth() / clonedDrawData->FramebufferScale.x);
			clonedDrawData->DisplaySize.y = std::min(clonedDrawData->DisplaySize.y, swapchain->GetHeight() / clonedDrawData->FramebufferScale.y);
			Renderer::GetImGuiRenderer()->RenderDrawData(Renderer::GetActiveCommandList(), clonedDrawData);
			DestroyClonedDrawData(clonedDrawData);
			});
	}

	void ImGuiLayer::UpdateImGuiWindows()
	{
		// 메인 창 밖의 패널은 메인 스레드가 직접 그리고, 폰트 텍스처는 다음 프레임에 ImGui가 고칠 수 있다.
		// 둘 다 렌더 스레드와 동시에 건드리면 안 되므로 방금 제출한 프레임이 끝날 때까지 기다린다
		if (hasPendingTextures || HasDetachedWindows())
		{
			Renderer::WaitForRenderThread();
		}

		ImGui::UpdatePlatformWindows();
		ImGui::RenderPlatformWindowsDefault();
	}

	void ImGuiLayer::SetDarkThemeColors()
	{
		auto& colors = ImGui::GetStyle().Colors;
		colors[ImGuiCol_WindowBg] = ImVec4{ 0.1f, 0.105f, 0.11f, 1.0f };

		// Headers
		colors[ImGuiCol_Header] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
		colors[ImGuiCol_HeaderHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
		colors[ImGuiCol_HeaderActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

		// Buttons
		colors[ImGuiCol_Button] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
		colors[ImGuiCol_ButtonHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
		colors[ImGuiCol_ButtonActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

		// Frame BG
		colors[ImGuiCol_FrameBg] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
		colors[ImGuiCol_FrameBgHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
		colors[ImGuiCol_FrameBgActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

		// Tabs
		colors[ImGuiCol_Tab] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
		colors[ImGuiCol_TabHovered] = ImVec4{ 0.38f, 0.3805f, 0.381f, 1.0f };
		colors[ImGuiCol_TabActive] = ImVec4{ 0.28f, 0.2805f, 0.281f, 1.0f };
		colors[ImGuiCol_TabUnfocused] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
		colors[ImGuiCol_TabUnfocusedActive] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };

		// Title
		colors[ImGuiCol_TitleBg] = ImVec4{ 0.1f, 0.105f, 0.11f, 1.0f };
		colors[ImGuiCol_TitleBgActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
		colors[ImGuiCol_TitleBgCollapsed] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
	}
}

