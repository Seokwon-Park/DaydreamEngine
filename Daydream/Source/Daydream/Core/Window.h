#pragma once

#include "TitleBarArea.h"
#include "WindowDefine.h"
#include "WindowPlacement.h"
#include "Daydream/Event/Event.h"
#include "Daydream/Graphics/Core/Swapchain.h"

namespace Liminal { struct Event; }

namespace Daydream
{
	struct WindowDesc
	{
		String title;
		UInt32 width;	// 테두리를 뺀 안쪽 크기, 픽셀
		UInt32 height;
		bool isVisible = true;
		bool hasCustomTitleBar = false;	// 앱이 제목 줄을 직접 그린다. 지금은 Windows에서만 되고 다른 OS에서는 OS의 것이 나온다
		Optional<WindowPlacement> placement;	// 있으면 크기 대신 쓴다. 모니터가 없어져서 잡을 수 없는 자리면 크기만 쓴다

		WindowDesc(const String& _title = "Daydream Engine",
			UInt32 _width = 1280,
			UInt32 _height = 720)
			:title(_title), width(_width), height(_height)
		{

		}
	};

	// 이 헤더는 창 라이브러리(Liminal)를 드러내지 않는다. 앱 프로젝트에는 그 헤더의 경로가 없다
	// Interface represending a desktop system based Window
	class DaydreamWindow
	{
	public:
		using EventCallbackFn = Function<void(Event&)>;
		using EventFilterFn = Function<bool(const Liminal::Event&)>;
		using TitleBarHitTestFn = Function<TitleBarArea(Vector2 _position)>;	// 안쪽 왼쪽 위 기준 픽셀

		DaydreamWindow() {};
		virtual ~DaydreamWindow() {}

		virtual void OnUpdate() = 0;
		virtual void BringToFront() = 0;   // 최소화했으면 되돌린다. 다른 프로그램을 쓰는 중이면 작업 표시줄만 깜빡일 수 있다
		virtual void Minimize() = 0;
		virtual void ToggleMaximize() = 0; // 최대화했으면 원래 크기로 되돌린다
		virtual void Close() = 0;          // OS의 닫기 버튼을 누른 것과 같다. WindowCloseEvent를 바로 보낸다
		virtual bool IsMaximized() const = 0;

		virtual UInt32 GetWidth() const = 0;
		virtual UInt32 GetHeight() const = 0;
		virtual WindowPlacement GetPlacement() const = 0;
		// 최대화했거나 최소화했으면 먼저 되돌린다. 모니터가 없어져서 잡을 수 없는 자리면 크기만 바꾼다. 스왑체인은 다음 OnUpdate에서 맞춘다
		virtual void SetPlacement(const WindowPlacement& _placement) = 0;
		const String& GetTitle() const { return desc.title; }
		virtual void SetTitle(const String& _title) = 0;

		// 앱이 제목 줄을 그려야 하는지. 거짓이면 OS가 그린다
		virtual bool HasCustomTitleBar() const = 0;
		// 마우스가 움직일 때마다 창을 만든 스레드에서 불린다. 정하지 않으면 창을 끌어서 옮길 수 없다
		virtual void SetTitleBarHitTest(const TitleBarHitTestFn& _hitTestFn) = 0;

		// Window attributes
		virtual void SetEventCallback(const EventCallbackFn& _callbackFn) = 0;
		// 이벤트를 엔진보다 먼저 받는다. true를 돌려주면 엔진은 그 이벤트를 받지 않는다. UI가 쓴다
		virtual void SetEventFilter(const EventFilterFn& _filterFn) = 0;
		virtual void SetVSync(bool _enabled) = 0;
		virtual bool IsVSync() const = 0;

		virtual int GetKeyState(int _key) const = 0;
		virtual int GetMouseState(int _mouse) const = 0;
		virtual Vector2 GetMousePos() const = 0;
		virtual void* GetNativeWindow() const = 0; // Liminal::Window*
		virtual void* GetOSWindow() const = 0; // OS의 창 핸들 (Windows에서는 HWND)

		virtual void SetKeyState(int _key, int _state) = 0;
		virtual bool GetIsKeyDown(int _key) const = 0;
		virtual void SetKeyDown(int _key) = 0;
		virtual bool GetIsMouseDown(int _key) const = 0;
		virtual void SetMouseDown(int _key) = 0;
		virtual void OnUpdateInputState() = 0;

		// 실패하면 이유를 로그에 남기고 nullptr을 돌려준다
		static UniquePtr<DaydreamWindow> Create(const WindowDesc& _desc = WindowDesc());
	protected:
		WindowDesc desc;
	private:
	};


}

