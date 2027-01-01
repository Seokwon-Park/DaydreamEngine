#pragma once

#include "Base/Time/TimeStep.h"

#include "Daydream/Core/EngineOptions.h"
#include "Daydream/Core/Window.h"
#include "Daydream/Event/ApplicationEvent.h"

namespace Reverie { class Context; }

namespace Daydream
{
	class AssetManager;
	class Gui;
	class RenderDevice;
	class Renderer;

	// 창, 렌더러, 에셋, GUI를 순서대로 만들고 거꾸로 지운다. 프로그램에 하나만 만든다.
	// 필요한 것만 꺼내서 넘긴다. Engine을 통째로 넘기면 이름만 바뀐 전역이 된다.
	//
	//	while (engine.BeginFrame())
	//	{
	//		editor.Update(engine.GetDeltaTime());
	//		engine.EndFrame();
	//	}
	class Engine
	{
	public:
		using EventCallback = Function<void(Event&)>;

		Engine();
		~Engine();

		Engine(const Engine&) = delete;
		Engine& operator=(const Engine&) = delete;

		// 실패하면 이유를 로그에 남기고 false를 돌려준다. 만든 것까지는 소멸자가 정리한다
		bool Start(const EngineOptions& _options);

		// 작업 폴더의 Asset에 있는 에셋을 등록한다. 작업 폴더를 프로젝트로 옮긴 뒤에 한 번만, BeginFrame과 EndFrame의 밖에서 부른다.
		// 돌아오면 렌더 스레드가 쉬고 있으므로 그리는 데 쓸 것을 이어서 만들어도 된다
		void LoadProjectAssets();

		// 끝낼 때가 되거나 GPU가 멈추면 렌더 스레드를 멈추고 false를 돌려준다. 그 뒤에는 그리는 데 쓰던 것을 지워도 된다.
		// true를 돌려줬으면 반드시 EndFrame을 부른다. 그 사이에 씬과 GUI를 그린다
		bool BeginFrame();
		void EndFrame();

		bool IsDeviceLost() const;   // GPU가 멈춰서 더 그릴 수 없다. 이유는 로그에 있다
		void RequestExit() { isRunning = false; }   // 이번 프레임을 마치고 끝낸다
		// 창의 닫기 버튼을 눌렀을 때 부른다. 정하지 않으면 바로 끝낸다. 끝내려면 여기서나 나중에 RequestExit을 부른다
		void SetCloseHandler(Function<void()> _handler) { closeHandler = Move(_handler); }

		// 엔진이 처리하고 남은 이벤트를 받는다. 창 메시지를 처리하는 동안 불린다
		void SetEventCallback(EventCallback _callback) { eventCallback = Move(_callback); }

		UInt32 GetFrameCount() const { return drawnFrameCount; }   // 지금까지 그린 프레임
		Float32 GetDeltaTime() const { return timeStep.GetDeltaTime(); }
		DaydreamWindow& GetWindow() { return *window; }
		RenderDevice& GetRenderDevice() { return *renderDevice; }
		Renderer& GetRenderer() { return *renderer; }
		AssetManager& GetAssetManager() { return *assetManager; }
		Reverie::Context& GetGuiContext();   // BeginFrame과 EndFrame 사이에서만 그린다
	private:
		bool CreateMainWindow(const EngineOptions& _options);
		bool InitRenderer(const EngineOptions& _options);

		void OnEvent(Event& _event);
		bool OnWindowClosed(WindowCloseEvent& _event);
		bool OnWindowResized(WindowResizeEvent& _event);
		bool OnWindowFocused(WindowFocusEvent& _event);

		UniquePtr<DaydreamWindow> window;
		UniquePtr<RenderDevice> renderDevice;   // 렌더러와 에셋, GUI가 쓰므로 창 다음으로 오래 남는다
		UniquePtr<Renderer> renderer;           // 에셋과 GUI의 리소스를 다 쓴 뒤에 지워야 하므로 그 둘보다 오래 남는다
		UniquePtr<AssetManager> assetManager;
		UniquePtr<Gui> gui;
		EventCallback eventCallback;
		Function<void()> closeHandler;

		TimeStep timeStep;
		UInt32 frameLimit = 0;   // 이만큼 그리고 끝낸다. 0이면 창을 닫을 때까지 그린다
		UInt32 drawnFrameCount = 0;
		bool isRunning = false;
	};
}
