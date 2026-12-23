#include "DaydreamPCH.h"

#include "Application.h"

#include "Input.h"
#include "KeyCodes.h"
#include "Base/IO/FileSystem.h"
#include "Daydream/ImGui/ImGuiLayer.h"
#include "Daydream/Gui/GuiLayer.h"
#include "Daydream/Asset/AssetManager.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Scene/Components/ComponentRegistry.h"
#include "Daydream/Graphics/Cache/GraphicsCacheRegistry.h"


namespace Daydream
{
	Application* Application::instance = nullptr;

	Application::Application(ApplicationSpecification _specification)
	{
		DAYDREAM_CORE_ASSERT(!instance, "Application already exists!");
		instance = this;

		appSpec = _specification;

		imGuiLayer = nullptr;
		guiLayer = nullptr;
		mainThreadID = std::this_thread::get_id();

		//testWindow = DaydreamWindow::Create(prop);
		//testWindow->SetEventCallback(BIND_EVENT_FN(OnEvent));
	}

	Application::~Application()
	{

	}

	void Application::ApplyOptions(const EngineOptions& _options)
	{
		appSpec.rendererAPI = _options.rendererAPI.value_or(appSpec.rendererAPI);
		appSpec.width = _options.width.value_or(appSpec.width);
		appSpec.height = _options.height.value_or(appSpec.height);
		appSpec.frameCount = _options.frameCount.value_or(appSpec.frameCount);
	}

	void Application::AttachLayer(Layer* _layer)
	{
		layerStack.PushLayer(_layer);
	}

	void Application::AttachOverlay(Layer* _overlay)
	{
		layerStack.PushOverlay(_overlay);
	}

	void Application::ReadConfig(const String& _fileName)
	{
		std::ifstream file(_fileName.CStr());
		DAYDREAM_CORE_ASSERT(!file.is_open(), "Cannot Open Configuration File!");

		String line;

		/*while (std::getline(file, line)) {
			if (line.find("API=") != std::string::npos) {
				api = line.substr(line.find("=") + 1);
				break;
			}
		}*/
	}

	bool Application::Init()
	{
		isRunning = true;

		// 셰이더가 없으면 아무것도 그릴 수 없다. 작업 폴더를 잘못 잡고 켰을 때 여기서 걸린다
		if (!FileSystem::IsDirectory("Asset"))
		{
			DAYDREAM_CORE_ERROR("Asset folder not found: {0}", FileSystem::GetAbsolutePath("Asset").ToString());
			return false;
		}

		if (!InitWindow())
		{
			DAYDREAM_CORE_ERROR("Failed To Initialize Main Window!");
			return false;
		}

		if (!InitRenderer())
		{
			DAYDREAM_CORE_ERROR("Failed To Initialize Renderer!");
			return false;
		}

		GraphicsCacheRegistry::Init();
		//에셋 매니저 초기화
		AssetManager::Init();
		AssetManager::LoadAssetMetadataFromDirectory("Asset");
		AssetManager::LoadAssetMetadataFromDirectory("Resource");

		AssetManager::CreateBuiltinAssets();
		AssetManager::LoadAssets(LoadPhase::Early);// 셰이더 때문에 renderer초기화 이후로 미룸


		imGuiLayer = new ImGuiLayer();
		AttachOverlay(imGuiLayer);
		guiLayer = new GuiLayer();
		AttachOverlay(guiLayer);

		ComponentRegistry::Init();
		Renderer::PostInit();

		return true;
	}

	bool Application::Run()
	{
		UInt32 drawnFrameCount = 0;
		while (isRunning)
		{
			timeStep.UpdateTime();
			float deltaTime = timeStep.GetDeltaTime();

			Renderer::BeginFrame(GetMainWindowPtr());
			Renderer::ExecutePreFrameCommands(); // if ExecutePreFrameCommandQueue is not empty

			for (Layer* layer : layerStack)
			{
				layer->OnUpdate(deltaTime);
			}
			imGuiLayer->SetMouseEnabled(!guiLayer->OwnsMouse());
			imGuiLayer->BeginImGui();
			for (Layer* layer : layerStack)
				layer->OnImGuiRender();
			imGuiLayer->EndImGui();
			Reverie::Context& gui = guiLayer->BeginGui(deltaTime);
			for (Layer* layer : layerStack)
				layer->OnGuiRender(gui);
			guiLayer->EndGui();

			Renderer::BeginRendering(GetMainWindowPtr(), Color::Blue);
			imGuiLayer->RenderImGui();
			guiLayer->RenderGui();
			Renderer::EndRendering(RenderingInfo());
			//Renderer::EndSwapchainRenderPass(mainWindow->GetSwapchain());
			//auto [x, y] = Input::GetMousePosition();
			////DAYDREAM_CORE_TRACE("{0}, {1}", x, y);

			//if (Input::GetMouseDown(Mouse::ButtonLeft))
			//{
			//	DAYDREAM_CORE_TRACE("MOUSE BUTTON DOWN TEST");
			//}

			//if (Input::GetMouseReleased(Mouse::ButtonLeft))
			//{
			//	DAYDREAM_CORE_TRACE("MOUSE BUTTON RELEASE TEST");
			//}

			//if (Input::GetMousePressed(Mouse::ButtonLeft))
			//{
			//	DAYDREAM_CORE_TRACE("MOUSE DOWN TEST");
			//}

			//if (Input::GetKeyPress(Key::B))
			//{
			//	DAYDREAM_CORE_TRACE("KEY PRESS TEST");
			//}

			//if (Input::GetKeyUp(Key::C))
			//{
			//	DAYDREAM_CORE_TRACE("KEY UP TEST");
			//}
			Renderer::EndFrame(GetMainWindowPtr());
			Renderer::Submit();
			imGuiLayer->UpdateImGuiWindows();

			mainWindow->OnUpdateInputState();
			mainWindow->OnUpdate();

			//testWindow->OnUpdate();

			drawnFrameCount++;
			if (drawnFrameCount == appSpec.frameCount)
			{
				RequestExit();
			}
		}
		return true;
	}
	bool Application::Exit()
	{
		// 렌더 스레드가 아직 그리는 중일 수 있으므로, 쓰고 있는 것을 지우기 전에 먼저 멈춘다
		Renderer::EnableRenderThread(false);

		ComponentRegistry::Shutdown();
		layerStack.Release();
		Renderer::WaitGPUIdle();
		AssetManager::Shutdown();
		GraphicsCacheRegistry::Shutdown();
		Renderer::Shutdown();
		WindowManager::Shutdown();
		mainWindow = nullptr;

		return true;
	}

	bool Application::InitWindow()
	{
		WindowManager::Init();

		//2. Create Main Window
		mainWindow = DaydreamWindow::Create(WindowDesc(appSpec.Name, appSpec.width, appSpec.height));
		if (mainWindow == nullptr)
		{
			return false;
		}
		mainWindow->SetEventCallback(BIND_EVENT_FN(OnEvent));
		mainWindow->SetVSync(true);

		//렌더러가 사용할 윈도우 설정
		//Renderer::RegisterWindow("TestWindow", testWindow.get());

		WindowManager::RegisterWindow(appSpec.Name, &GetMainWindow());
		return true;
	}

	bool Application::InitRenderer()
	{
		//렌더러 초기화
		if (!Renderer::Init(appSpec.rendererAPI))
		{
			return false;
		}
		//렌더러에서 윈도우에 대한 스왑체인 생성
		if (!Renderer::CreateSwapchain(*mainWindow))
		{
			return false;
		}
		return true;
	}

	void Application::OnEvent(Event& _event)
	{
		EventDispatcher dispatcher(_event);
		//_event의 타입이 WindowCloseEvent에 해당하면 OnWindowClose를 실행시킨다.
		dispatcher.Dispatch<WindowFocusEvent>(BIND_EVENT_FN(OnWindowFocused));
		dispatcher.Dispatch<WindowCloseEvent>(BIND_EVENT_FN(OnWindowClosed));
		dispatcher.Dispatch<WindowResizeEvent>(BIND_EVENT_FN(OnWindowResized));

		for (Array<Layer*>::Iterator itr = layerStack.end(); itr != layerStack.begin();)
		{
			if (_event.handled) // if Event is already handled then break;
				break;
			//check event for layer
			(*--itr)->OnEvent(_event);
		}

		//DAYDREAM_CORE_TRACE("{0}", _event.ToString());
	}

	bool Application::OnWindowClosed(WindowCloseEvent& _event)
	{
		isRunning = false;
		return true;
	}
	bool Application::OnWindowResized(WindowResizeEvent& _event)
	{
		if (_event.GetWidth() == 0 || _event.GetHeight() == 0)
		{
			isMinimized = true;
			return false;
		}

		//DAYDREAM_CORE_INFO("Window Resized : [ {0} , {1} ]", _event.GetWidth(), _event.GetHeight());
		isMinimized = false;
		DaydreamWindow* window = WindowManager::GetWindow(_event.GetWindowName());
		if (window == nullptr)
		{
			DAYDREAM_CORE_ASSERT(false, "Window Resize Error!");
			return true;
		}
		Renderer::OnSwapchainResize(window, _event.GetWidth(), _event.GetHeight());

		return false;
	}
	bool Application::OnWindowFocused(WindowFocusEvent& _e)
	{
		if (_e.GetIsFocused() == true)
		{
			DAYDREAM_CORE_INFO("{0} Window is now focused", _e.GetWindowName());
			//	Renderer::SetWindow(_e.GetWindowName());
		}
		return false;
	}
}
