#include "DaydreamPCH.h"
#include "Engine.h"

#include "Base/IO/FileSystem.h"
#include "Daydream/Asset/AssetManager.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Gui/Gui.h"

namespace Daydream
{
	namespace
	{
		RendererAssets FindRendererAssets(AssetManager& _assetManager)
		{
			return
			{
				.equirectangularPipeline = _assetManager.GetAsset<ShaderPipeline>(AssetDefaults::EquirectangularPipelineHandle),
				.irradiancePipeline = _assetManager.GetAsset<ShaderPipeline>(AssetDefaults::IrradiancePipelineHandle),
				.prefilterPipeline = _assetManager.GetAsset<ShaderPipeline>(AssetDefaults::PrefilterPipelineHandle),
				.brdfPipeline = _assetManager.GetAsset<ShaderPipeline>(AssetDefaults::BRDFPipelineHandle),
				.resizePipeline = _assetManager.GetAsset<ShaderPipeline>(AssetDefaults::ResizePipelineHandle),
				.quadMesh = _assetManager.GetAsset<Mesh>(AssetDefaults::QuadMeshHandle),
				.boxMesh = _assetManager.GetAsset<Mesh>(AssetDefaults::BoxMeshHandle),
				.defaultSky = _assetManager.GetAsset<Texture2D>(AssetDefaults::SkyPanoramaHandle),
			};
		}
	}

	Engine::Engine() = default;

	Engine::~Engine()
	{
		// 창과 GUI를 지우는 동안에도 창 이벤트가 온다. 이미 지운 것을 부르지 않게 먼저 끊는다
		if (window != nullptr)
		{
			window->SetEventCallback([](Event&) {});
		}

		// 시작하다가 실패하면 BeginFrame을 거치지 않고 여기로 온다
		Renderer::EnableRenderThread(false);

		gui.Reset();
		Renderer::WaitGPUIdle();
		assetManager.Reset();
		Renderer::Shutdown();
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

		if (!InitRenderer(_options.rendererAPI))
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
		assetManager->CreateBuiltinAssets();

		gui = MakeUnique<Gui>(*window, *renderDevice);

		Renderer::PostInit(FindRendererAssets(*assetManager));

		frameLimit = _options.frameCount;
		isRunning = true;
		return true;
	}

	bool Engine::BeginFrame()
	{
		if (!isRunning)
		{
			// 렌더 스레드가 아직 그리는 중일 수 있으므로, 부른 쪽이 쓰던 것을 지우기 전에 멈춘다
			Renderer::EnableRenderThread(false);
			return false;
		}

		timeStep.UpdateTime();

		Renderer::BeginFrame(window.Get());
		Renderer::ExecutePreFrameCommands();

		gui->BeginGui(timeStep.GetDeltaTime());
		return true;
	}

	void Engine::EndFrame()
	{
		// 패널이 방금 불러온 텍스처도 이번 프레임에 그리므로, 그리기 전에 데이터를 올린다
		Renderer::ExecutePreFrameCommands();
		gui->EndGui();

		Renderer::BeginRendering(window.Get(), Color::Blue);
		gui->RenderGui();
		Renderer::EndRendering(RenderingInfo());
		Renderer::EndFrame(window.Get());
		gui->RenderDetachedWindows();
		Renderer::Submit();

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
		window = DaydreamWindow::Create(WindowDesc(_options.windowTitle, _options.width, _options.height));
		if (window == nullptr)
		{
			return false;
		}
		window->SetEventCallback(BIND_EVENT_FN(OnEvent));
		window->SetVSync(true);
		return true;
	}

	bool Engine::InitRenderer(RendererAPIType _rendererAPI)
	{
		renderDevice = RenderDevice::Create(_rendererAPI);
		if (renderDevice == nullptr)
		{
			DAYDREAM_CORE_ERROR("Unsupported graphics API! ({0})", static_cast<Int32>(_rendererAPI));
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

		Renderer::Init(*renderDevice);
		return Renderer::CreateSwapchain(*window);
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
		RequestExit();
		return true;
	}

	bool Engine::OnWindowResized(WindowResizeEvent& _event)
	{
		if (_event.GetWidth() == 0 || _event.GetHeight() == 0)
		{
			return false;
		}

		Renderer::OnSwapchainResize(window.Get(), _event.GetWidth(), _event.GetHeight());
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
