#pragma once

#include "Base/Time/TimeStep.h"

#include "Daydream/Core/EngineOptions.h"
#include "Daydream/Core/Window.h"
#include "Daydream/Core/WindowManager.h"
#include "Daydream/Core/LayerStack.h"
#include "Daydream/Event/KeyEvent.h"
#include "Daydream/Event/ApplicationEvent.h"

#include "Daydream/ImGui/ImGuiLayer.h"

int main(int argc, char** argv);

namespace Daydream
{
	struct ApplicationSpecification
	{
		String Name = "Daydream Application";
		UInt32 width = 1280;
		UInt32 height = 720;
		RendererAPIType rendererAPI = RendererAPIType::OpenGL;
		UInt32 frameCount = 0; // 이만큼 그리고 끝낸다. 0이면 창을 닫을 때까지 그린다
	};

	class GuiLayer;

	class DAYDREAM_API Application
	{
	public:
		Application(ApplicationSpecification _specification);
		virtual ~Application();

		inline static Application& GetInstance() { return *instance; }
		inline DaydreamWindow& GetMainWindow() { return *mainWindow; }
		inline DaydreamWindow* GetMainWindowPtr() { return mainWindow.Get(); }

		void AttachLayer(Layer* _layer);
		void AttachOverlay(Layer* _overlay);

		ImGuiLayer* GetImGuiLayer() { return imGuiLayer; }

		void RequestExit() { isRunning = false; }   // 이번 프레임을 마치고 끝낸다
	protected:
		virtual bool Init();
		virtual bool Run();
		virtual bool Exit();

		bool InitWindow();
		bool InitRenderer();
	private:
		friend int ::main(int argc, char** argv);

		// 명령줄에서 정한 값으로 앱이 정한 값을 덮어쓴다. Init보다 먼저 부른다
		void ApplyOptions(const EngineOptions& _options);

		void OnEvent(Event& _e);
		bool OnWindowClosed(WindowCloseEvent& _e);
		bool OnWindowResized(WindowResizeEvent& _e);
		bool OnWindowFocused(WindowFocusEvent& _e);

		UniquePtr<DaydreamWindow> mainWindow;

		bool isRunning = false;
		static Application* instance;

		ApplicationSpecification appSpec;

		//Layers
		ImGuiLayer* imGuiLayer;
		GuiLayer* guiLayer;
		LayerStack layerStack;

		TimeStep timeStep;
	};

	// To be defined in client
	Application* CreateApplication();
}

