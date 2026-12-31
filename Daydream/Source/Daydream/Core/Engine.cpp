#include "DaydreamPCH.h"
#include "Engine.h"

#include "Base/IO/FileSystem.h"
#include "Daydream/Asset/AssetManager.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Graphics/Core/UploadQueue.h"
#include "Daydream/Graphics/Resources/Mesh.h"
#include "Daydream/Graphics/Resources/ShaderPipeline.h"
#include "Daydream/Gui/Gui.h"

namespace Daydream
{
	Engine::Engine() = default;

	Engine::~Engine()
	{
		// 창과 GUI를 지우는 동안에도 창 이벤트가 온다. 이미 지운 것을 부르지 않게 먼저 끊는다
		if (window != nullptr)
		{
			window->SetEventCallback([](Event&) {});
		}

		// 시작하다가 실패하면 BeginFrame을 거치지 않고 여기로 온다. 렌더러를 만들기 전일 수도 있다
		if (renderer != nullptr)
		{
			renderer->StopRenderThread();
			renderDevice->WaitIdle();
		}

		gui.Reset();
		assetManager.Reset();
		renderer.Reset();
		renderDevice.Reset();
		window.Reset();
	}

	bool Engine::Start(const EngineOptions& _options)
	{
		// 셰이더가 없으면 아무것도 그릴 수 없다. 작업 폴더를 잘못 잡고 켰을 때 여기서 걸린다
		if (!FileSystem::IsDirectory("Asset"))
		{
			DAYDREAM_CORE_ERROR("Asset folder not found: {0}", FileSystem::GetAbsolutePath("Asset").ToString());
			return false;
		}

		if (!CreateMainWindow(_options))
		{
			DAYDREAM_CORE_ERROR("Failed To Initialize Main Window!");
			return false;
		}

		if (!InitRenderer(_options))
		{
			DAYDREAM_CORE_ERROR("Failed To Initialize Renderer!");
			return false;
		}

		assetManager = MakeUnique<AssetManager>(*renderDevice);
		if (!assetManager->Init())
		{
			DAYDREAM_CORE_ERROR("Failed To Initialize Asset Manager!");
			return false;
		}
		assetManager->LoadAssetMetadataFromDirectory("Asset");
		assetManager->LoadAssetMetadataFromDirectory("Resource");
		if (!assetManager->CreateBuiltinAssets())
		{
			DAYDREAM_CORE_ERROR("Failed To Create The Shaders, Textures And Meshes Of The Engine!");
			return false;
		}

		gui = MakeUnique<Gui>(*window, *renderDevice);
		if (!gui->IsValid())
		{
			DAYDREAM_CORE_ERROR("Failed To Initialize The GUI!");
			return false;
		}

		renderer->PostInit(assetManager->GetAsset<ShaderPipeline>(AssetDefaults::ResizePipelineHandle), assetManager->GetAsset<Mesh>(AssetDefaults::QuadMeshHandle));

		frameLimit = _options.frameCount;
		isRunning = true;
		return true;
	}

	bool Engine::BeginFrame()
	{
		if (!isRunning || IsDeviceLost())
		{
			// 렌더 스레드가 아직 그리는 중일 수 있으므로, 부른 쪽이 쓰던 것을 지우기 전에 멈춘다
			renderer->StopRenderThread();
			return false;
		}

		timeStep.UpdateTime();

		renderer->BeginFrame(*window);
		renderDevice->GetUploadQueue().RecordPending(renderer->GetRecorder());

		gui->BeginGui(timeStep.GetDeltaTime());
		return true;
	}

	bool Engine::IsDeviceLost() const
	{
		return renderDevice->IsLost();
	}

	void Engine::EndFrame()
	{
		// 패널이 방금 불러온 텍스처도 이번 프레임에 그리므로, 그리기 전에 데이터를 올린다
		CommandRecorder& recorder = renderer->GetRecorder();
		const Swapchain& swapchain = renderer->GetSwapchain(*window);
		renderDevice->GetUploadQueue().RecordPending(recorder);
		gui->EndGui(recorder, swapchain);

		recorder.BeginRendering(swapchain, Color::Blue);
		gui->RenderGui(recorder);
		recorder.EndRendering(RenderingInfo());
		renderer->EndFrame(*window);
		gui->RenderDetachedWindows(*renderer);
		renderer->Submit();

		window->OnUpdateInputState();
		window->OnUpdate();

		drawnFrameCount++;
		if (drawnFrameCount == frameLimit)
		{
			RequestExit();
		}
	}

	Reverie::Context& Engine::GetGuiContext()
	{
		return gui->GetContext();
	}

	bool Engine::CreateMainWindow(const EngineOptions& _options)
	{
		WindowDesc desc(_options.windowTitle, _options.width, _options.height);
		desc.placement = _options.windowPlacement;
		desc.isVisible = !_options.isHidden;
		desc.hasCustomTitleBar = _options.hasCustomTitleBar;
		window = DaydreamWindow::Create(desc);
		if (window == nullptr)
		{
			return false;
		}
		window->SetEventCallback(BIND_EVENT_FN(OnEvent));
		window->SetVSync(!_options.isHidden);   // 볼 사람이 없으면 화면에 맞춰 기다릴 이유가 없다
		return true;
	}

	bool Engine::InitRenderer(const EngineOptions& _options)
	{
		renderDevice = RenderDevice::Create(_options.rendererAPI);
		if (renderDevice == nullptr)
		{
			DAYDREAM_CORE_ERROR("Unsupported graphics API! ({0})", static_cast<Int32>(_options.rendererAPI));
			return false;
		}
		if (!renderDevice->Init())
		{
			return false;
		}

		const RendererAPIInfo& info = renderDevice->GetAPIInfo();
		DAYDREAM_RENDERER_INFO("{}", info.APIName);
		DAYDREAM_RENDERER_INFO("  Vendor: {0}", info.vendor);
		DAYDREAM_RENDERER_INFO("  GPU Info: {0}", info.physicalDeviceInfo);
		DAYDREAM_RENDERER_INFO("  Version: {0}", info.version);

		renderer = MakeUnique<Renderer>(*renderDevice, _options.useRenderThread);
		return renderer->CreateSwapchain(*window);
	}

	void Engine::OnEvent(Event& _event)
	{
		EventDispatcher dispatcher(_event);
		dispatcher.Dispatch<WindowFocusEvent>(BIND_EVENT_FN(OnWindowFocused));
		dispatcher.Dispatch<WindowCloseEvent>(BIND_EVENT_FN(OnWindowClosed));
		dispatcher.Dispatch<WindowResizeEvent>(BIND_EVENT_FN(OnWindowResized));

		if (!_event.handled && eventCallback)
		{
			eventCallback(_event);
		}
	}

	bool Engine::OnWindowClosed(WindowCloseEvent& _event)
	{
		if (closeHandler) closeHandler();
		else RequestExit();
		return true;
	}

	bool Engine::OnWindowResized(WindowResizeEvent& _event)
	{
		if (_event.GetWidth() == 0 || _event.GetHeight() == 0)
		{
			return false;
		}

		renderer->OnSwapchainResize(*window, _event.GetWidth(), _event.GetHeight());
		return false;
	}

	bool Engine::OnWindowFocused(WindowFocusEvent& _event)
	{
		if (_event.GetIsFocused())
		{
			DAYDREAM_CORE_INFO("{0} Window is now focused", _event.GetWindowName());
		}
		return false;
	}
}
