#include "DaydreamPCH.h"
#include "LiminalWindow.h"

#include "Daydream/Event/ApplicationEvent.h"
#include "Daydream/Event/KeyEvent.h"
#include "Daydream/Event/MouseEvent.h"

#include "Liminal/Liminal.h"

namespace Daydream
{
	namespace
	{
		Array<LiminalWindow*> openWindows; // 이벤트는 모든 창의 것이 한 줄로 오므로 받을 창을 여기서 찾는다

		constexpr KeyCode UnknownKey = 0;

		// Liminal의 키 번호는 USB HID 값이다. 엔진에 없는 키(한/영, 한자, 전원)는 UnknownKey
		KeyCode ToKeyCode(Liminal::Key _key)
		{
			using LiminalKey = Liminal::Key;
			const auto isBetween = [_key](LiminalKey _first, LiminalKey _last) { return _key >= _first && _key <= _last; };
			const auto from = [_key](LiminalKey _first, KeyCode _code) { return static_cast<KeyCode>(_code + (static_cast<int>(_key) - static_cast<int>(_first))); };

			// 양쪽 다 번호가 이어져 있는 묶음
			if (isBetween(LiminalKey::A, LiminalKey::Z)) return from(LiminalKey::A, Key::A);
			if (isBetween(LiminalKey::D1, LiminalKey::D9)) return from(LiminalKey::D1, Key::D1);
			if (isBetween(LiminalKey::F1, LiminalKey::F12)) return from(LiminalKey::F1, Key::F1);
			if (isBetween(LiminalKey::F13, LiminalKey::F24)) return from(LiminalKey::F13, Key::F13);
			if (isBetween(LiminalKey::KP1, LiminalKey::KP9)) return from(LiminalKey::KP1, Key::KP1);

			switch (_key)
			{
			case LiminalKey::D0: return Key::D0;
			case LiminalKey::Enter: return Key::Enter;
			case LiminalKey::Escape: return Key::Escape;
			case LiminalKey::Backspace: return Key::Backspace;
			case LiminalKey::Tab: return Key::Tab;
			case LiminalKey::Space: return Key::Space;
			case LiminalKey::Minus: return Key::Minus;
			case LiminalKey::Equal: return Key::Equal;
			case LiminalKey::LeftBracket: return Key::LeftBracket;
			case LiminalKey::RightBracket: return Key::RightBracket;
			case LiminalKey::Backslash: return Key::Backslash;
			case LiminalKey::NonUSHash: return Key::World1;
			case LiminalKey::NonUSBackslash: return Key::World2;
			case LiminalKey::Semicolon: return Key::Semicolon;
			case LiminalKey::Apostrophe: return Key::Apostrophe;
			case LiminalKey::Grave: return Key::GraveAccent;
			case LiminalKey::Comma: return Key::Comma;
			case LiminalKey::Period: return Key::Period;
			case LiminalKey::Slash: return Key::Slash;
			case LiminalKey::CapsLock: return Key::CapsLock;
			case LiminalKey::PrintScreen: return Key::PrintScreen;
			case LiminalKey::ScrollLock: return Key::ScrollLock;
			case LiminalKey::Pause: return Key::Pause;
			case LiminalKey::Insert: return Key::Insert;
			case LiminalKey::Home: return Key::Home;
			case LiminalKey::PageUp: return Key::PageUp;
			case LiminalKey::Delete: return Key::Delete;
			case LiminalKey::End: return Key::End;
			case LiminalKey::PageDown: return Key::PageDown;
			case LiminalKey::Right: return Key::Right;
			case LiminalKey::Left: return Key::Left;
			case LiminalKey::Down: return Key::Down;
			case LiminalKey::Up: return Key::Up;
			case LiminalKey::NumLock: return Key::NumLock;
			case LiminalKey::KPDivide: return Key::KPDivide;
			case LiminalKey::KPMultiply: return Key::KPMultiply;
			case LiminalKey::KPSubtract: return Key::KPSubtract;
			case LiminalKey::KPAdd: return Key::KPAdd;
			case LiminalKey::KPEnter: return Key::KPEnter;
			case LiminalKey::KP0: return Key::KP0;
			case LiminalKey::KPDecimal: return Key::KPDecimal;
			case LiminalKey::KPEqual: return Key::KPEqual;
			case LiminalKey::Menu: return Key::Menu;
			case LiminalKey::LeftControl: return Key::LeftControl;
			case LiminalKey::LeftShift: return Key::LeftShift;
			case LiminalKey::LeftAlt: return Key::LeftAlt;
			case LiminalKey::LeftSuper: return Key::LeftSuper;
			case LiminalKey::RightControl: return Key::RightControl;
			case LiminalKey::RightShift: return Key::RightShift;
			case LiminalKey::RightAlt: return Key::RightAlt;
			case LiminalKey::RightSuper: return Key::RightSuper;
			default: return UnknownKey;
			}
		}

		MouseCode ToMouseCode(Liminal::MouseButton _button)
		{
			switch (_button)
			{
			case Liminal::MouseButton::Left: return Mouse::ButtonLeft;
			case Liminal::MouseButton::Right: return Mouse::ButtonRight;
			case Liminal::MouseButton::Middle: return Mouse::ButtonMiddle;
			case Liminal::MouseButton::X1: return Mouse::Button3;
			default: return Mouse::Button4;
			}
		}

		// 저장한 자리의 제목 줄을 지금 있는 모니터에서 잡을 수 있는지
		bool IsReachable(const WindowPlacement& _placement, bool _hasCustomTitleBar)
		{
			constexpr Int32 TitleHeight = 30;
			constexpr Int32 MinVisible = 100;

			Liminal::MonitorInfo monitors[16];
			const size_t count = Math::Min(Liminal::GetMonitors(monitors, std::size(monitors)), std::size(monitors));
			for (size_t i = 0; i < count; i++)
			{
				const Liminal::MonitorInfo& monitor = monitors[i];
				const Int32 left = Math::Max(_placement.x, monitor.workX);
				const Int32 right = Math::Min(_placement.x + static_cast<Int32>(_placement.width), monitor.workX + monitor.workWidth);
				const Int32 titleTop = _hasCustomTitleBar ? _placement.y : _placement.y - TitleHeight;   // 직접 그린 제목 줄은 안쪽에 있다
				if (right - left >= MinVisible && titleTop >= monitor.workY - TitleHeight / 2 && titleTop + TitleHeight <= monitor.workY + monitor.workHeight) return true;
			}
			return false;
		}

		// _userData는 LiminalWindow의 titleBarHitTest다
		Liminal::WindowArea OnHitTest(const Liminal::Window& _window, float _x, float _y, void* _userData)
		{
			const Float32 scale = _window.GetContentScale();
			switch ((*static_cast<const DaydreamWindow::TitleBarHitTestFn*>(_userData))(Vector2(_x * scale, _y * scale)))
			{
			case TitleBarArea::Caption: return Liminal::WindowArea::Caption;
			case TitleBarArea::MaximizeButton: return Liminal::WindowArea::MaximizeButton;
			default: return Liminal::WindowArea::Client;
			}
		}
	}

	LiminalWindow::LiminalWindow(const WindowDesc& _desc)
	{
		desc = _desc;
		keyStates.Resize(Key::Last, DAYDREAM_IDLE);
		keyDownChecker.Resize(Key::Last, false);
		mouseStates.Resize(Mouse::ButtonLast + 1, DAYDREAM_IDLE);
		mouseDownChecker.Resize(Mouse::ButtonLast + 1, false);

		DAYDREAM_CORE_INFO("Create Window {0} ({1}, {2})", desc.title, desc.width, desc.height);

		if (openWindows.IsEmpty() && !Liminal::Initialize())
		{
			DAYDREAM_CORE_ERROR("Could not initialize Liminal!");
			return;
		}

		Liminal::WindowDesc windowDesc;
		windowDesc.title = desc.title.CStr();
		windowDesc.visible = false;
		windowDesc.systemImeUI = false; // 조합 중인 글자는 ReverieGUI의 입력란이 그린다
		windowDesc.customTitleBar = desc.hasCustomTitleBar;
		window = Liminal::Window::Create(windowDesc);
		if (window == nullptr)
		{
			DAYDREAM_CORE_ERROR("Could not create the window!");
			if (openWindows.IsEmpty())
			{
				Liminal::Shutdown();
			}
			return;
		}
		openWindows.Add(this);

		// Create에 넘기는 크기는 배율을 곱하기 전의 값이다. desc는 픽셀이므로 만든 뒤에 맞춘다
		if (desc.placement && IsReachable(*desc.placement, window->HasCustomTitleBar()))
		{
			window->SetContentRect(desc.placement->x, desc.placement->y, { static_cast<Int32>(desc.placement->width), static_cast<Int32>(desc.placement->height) });
		}
		else
		{
			const UInt32 wantedWidth = desc.placement ? desc.placement->width : desc.width;
			const UInt32 wantedHeight = desc.placement ? desc.placement->height : desc.height;
			window->SetFramebufferSize({ static_cast<Int32>(wantedWidth), static_cast<Int32>(wantedHeight) });
		}
		if (desc.isVisible) window->Show();
		placement = ReadPlacement();
		if (desc.isVisible && desc.placement && desc.placement->isMaximized)
		{
			window->Maximize();
		}

		// 화면보다 큰 창은 Windows가 줄인다. 스왑체인을 실제 크기로 만들어야 한다
		const Liminal::Extent size = window->GetFramebufferSize();
		width = static_cast<UInt32>(size.width);
		height = static_cast<UInt32>(size.height);
	}

	LiminalWindow::~LiminalWindow()
	{
		if (window == nullptr)
		{
			return;
		}

		Liminal::Window::Destroy(window);
		openWindows.RemoveAt(openWindows.Find(this));
		if (openWindows.IsEmpty())
		{
			Liminal::Shutdown();
		}
	}

	void* LiminalWindow::GetOSHandle(const Liminal::Window& _window)
	{
		const Liminal::NativeHandle handle = _window.GetNativeHandle();
		switch (handle.type)
		{
		case Liminal::NativeHandleType::Win32: return handle.win32.hwnd;
		case Liminal::NativeHandleType::Cocoa: return handle.cocoa.nsWindow;
		case Liminal::NativeHandleType::X11: return reinterpret_cast<void*>(static_cast<std::uintptr_t>(handle.x11.window));
		case Liminal::NativeHandleType::Wayland: return handle.wayland.surface;
		default: return nullptr;
		}
	}

	void LiminalWindow::OnUpdate()
	{
		// 최소화하면 화면에 낼 것이 없어 수직 동기화로도 기다리지 않는다. 메시지가 오면 바로 깨어난다
		constexpr double MinimizedFrameSeconds = 0.1;
		if (window->IsMinimized()) Liminal::WaitEvents(MinimizedFrameSeconds);
		else Liminal::PollEvents();

		Liminal::Event event;
		while (Liminal::NextEvent(event))
		{
			// UI가 끌어낸 창의 이벤트도 섞여 있으므로 창을 찾기 전에 묻는다
			if (eventFilter && eventFilter(event)) continue;

			for (LiminalWindow* target : openWindows)
			{
				if (target->window->GetID() == event.window) target->HandleEvent(event);
			}
		}

		// 테두리를 끄는 동안의 크기 이벤트는 놓은 뒤에 한꺼번에 온다. 스왑체인은 마지막 크기로 한 번만 바꾼다
		for (LiminalWindow* target : openWindows)
		{
			target->UpdateSize();
			target->UpdatePlacement();
		}
	}

	void LiminalWindow::BringToFront()
	{
		if (window->IsMinimized()) window->Restore();
		window->Focus();
	}

	void LiminalWindow::Minimize()
	{
		window->Minimize();
	}

	void LiminalWindow::ToggleMaximize()
	{
		if (window->IsMaximized()) window->Restore();
		else window->Maximize();
	}

	void LiminalWindow::Close()
	{
		Dispatch(WindowCloseEvent());
	}

	bool LiminalWindow::IsMaximized() const
	{
		return window->IsMaximized();
	}

	void LiminalWindow::SetPlacement(const WindowPlacement& _placement)
	{
		// 최대화한 창을 최소화했으면 한 번 되돌려도 최대화 상태다
		if (window->IsMinimized()) window->Restore();
		if (window->IsMaximized()) window->Restore();

		const Liminal::Extent size = { static_cast<Int32>(_placement.width), static_cast<Int32>(_placement.height) };
		if (IsReachable(_placement, window->HasCustomTitleBar())) window->SetContentRect(_placement.x, _placement.y, size);
		else window->SetFramebufferSize(size);
		placement = ReadPlacement();
		if (_placement.isMaximized) window->Maximize();
	}

	void LiminalWindow::SetTitle(const String& _title)
	{
		desc.title = _title;
		window->SetTitle(desc.title.CStr());
	}

	bool LiminalWindow::HasCustomTitleBar() const
	{
		return window->HasCustomTitleBar();
	}

	void LiminalWindow::SetTitleBarHitTest(const TitleBarHitTestFn& _hitTestFn)
	{
		titleBarHitTest = _hitTestFn;
		window->SetHitTest(titleBarHitTest ? OnHitTest : nullptr, &titleBarHitTest);
	}

	void LiminalWindow::HandleEvent(const Liminal::Event& _event)
	{
		switch (_event.type)
		{
		case Liminal::EventType::WindowClose: Dispatch(WindowCloseEvent()); break;
		case Liminal::EventType::WindowFocus: Dispatch(WindowFocusEvent(true, desc.title)); break;
		case Liminal::EventType::WindowBlur: Dispatch(WindowFocusEvent(false, desc.title)); break;

		case Liminal::EventType::WindowMove:
		case Liminal::EventType::FramebufferResize:
		case Liminal::EventType::WindowRestore: isPlacementChanged = true; break;

		case Liminal::EventType::KeyDown: OnKey(ToKeyCode(_event.key.key), true); break;
		case Liminal::EventType::KeyUp: OnKey(ToKeyCode(_event.key.key), false); break;
		case Liminal::EventType::TextInput: Dispatch(KeyTypedEvent(static_cast<int>(_event.text.codepoint))); break;

		case Liminal::EventType::MouseButtonDown: OnMouseButton(ToMouseCode(_event.button.button), true); break;
		case Liminal::EventType::MouseButtonUp: OnMouseButton(ToMouseCode(_event.button.button), false); break;
		case Liminal::EventType::MouseWheel: Dispatch(MouseScrolledEvent(_event.wheel.dx, _event.wheel.dy)); break;
		case Liminal::EventType::MouseMove:
		{
			const Float32 scale = window->GetContentScale();
			Dispatch(MouseMovedEvent(_event.motion.x * scale, _event.motion.y * scale));
			break;
		}
		default: break;
		}
	}

	void LiminalWindow::OnKey(KeyCode _key, bool _isDown)
	{
		if (_key == UnknownKey) return;

		const UInt16 state = keyStates[_key];
		const bool wasDown = state == DAYDREAM_PRESS || state == DAYDREAM_REPEAT;
		if (_isDown)
		{
			Dispatch(KeyPressedEvent(_key, wasDown ? 1 : 0));
			keyStates[_key] = wasDown ? DAYDREAM_REPEAT : DAYDREAM_PRESS;
		}
		else if (wasDown) // 아니면 누른 것을 UI가 가져갔다
		{
			Dispatch(KeyReleasedEvent(_key));
			keyStates[_key] = DAYDREAM_RELEASE;
			keyDownChecker[_key] = false;
		}
	}

	void LiminalWindow::OnMouseButton(MouseCode _button, bool _isDown)
	{
		if (_isDown)
		{
			mouseStates[_button] = DAYDREAM_PRESS;
			Dispatch(MouseButtonPressedEvent(_button));
		}
		else if (mouseStates[_button] == DAYDREAM_PRESS)
		{
			mouseStates[_button] = DAYDREAM_RELEASE;
			mouseDownChecker[_button] = false;
			Dispatch(MouseButtonReleasedEvent(_button));
		}
	}

	void LiminalWindow::UpdateSize()
	{
		// 최소화된 동안에는 0이다. 되살릴 때 크기가 그대로여도 스왑체인을 다시 맞추게 한다
		const Liminal::Extent size = window->IsMinimized() ? Liminal::Extent() : window->GetFramebufferSize();
		if (static_cast<UInt32>(size.width) == width && static_cast<UInt32>(size.height) == height) return;

		width = static_cast<UInt32>(size.width);
		height = static_cast<UInt32>(size.height);
		Dispatch(WindowResizeEvent(desc.title, width, height));
	}

	void LiminalWindow::UpdatePlacement()
	{
		// 최소화한 창은 어디에 있었는지 알 수 없다. 최소화하기 전의 것을 그대로 둔다
		if (window->IsMinimized() || window->IsFullscreen()) return;

		placement.isMaximized = window->IsMaximized();
		if (placement.isMaximized) return;

		// 최대화하는 도중에는 위치만 먼저 바뀌어 있을 수 있다. 이벤트가 온 뒤에는 상태도 바뀌어 있으므로 그때만 읽는다
		if (isPlacementChanged) placement = ReadPlacement();
		isPlacementChanged = false;
	}

	WindowPlacement LiminalWindow::ReadPlacement() const
	{
		WindowPlacement result;
		const Liminal::Extent size = window->GetFramebufferSize();
		window->GetContentPosition(result.x, result.y);
		result.width = static_cast<UInt32>(size.width);
		result.height = static_cast<UInt32>(size.height);
		return result;
	}

	void LiminalWindow::Dispatch(Event&& _event)
	{
		if (eventCallback) eventCallback(_event);
	}

	Vector2 LiminalWindow::GetMousePos() const
	{
		// 이벤트로 받은 위치는 마우스가 UI의 다른 창 위에 있는 동안 멈춰 있으므로 OS에 묻는다
		Int32 mouseX = 0;
		Int32 mouseY = 0;
		Int32 windowX = 0;
		Int32 windowY = 0;
		Liminal::GetGlobalCursorPosition(mouseX, mouseY);
		window->GetContentPosition(windowX, windowY);
		const Float32 scale = Liminal::DesktopUsesPixels() ? 1.0f : window->GetContentScale();
		return Vector2(static_cast<Float32>(mouseX - windowX) * scale, static_cast<Float32>(mouseY - windowY) * scale);
	}

	void LiminalWindow::OnUpdateInputState()
	{
		for (Array<UInt16>* states : { &keyStates, &mouseStates })
		{
			for (UInt16& state : *states)
			{
				if (state == DAYDREAM_RELEASE) state = DAYDREAM_IDLE;
			}
		}
	}
}
