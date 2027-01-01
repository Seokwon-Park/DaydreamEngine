#pragma once

#include "Daydream/Core/KeyCodes.h"
#include "Daydream/Core/MouseCodes.h"
#include "Daydream/Core/Window.h"

namespace Liminal
{
	class Window;
}

namespace Daydream
{
	// Liminal로 만든 창. OS마다 다른 부분은 Liminal이 맡으므로 모든 OS가 이 클래스 하나를 쓴다.
	// 크기와 마우스 위치는 모두 픽셀이다. 배율이 100%가 아닌 모니터에서도 스왑체인과 크기가 같다.
	class LiminalWindow : public DaydreamWindow
	{
	public:
		LiminalWindow(const WindowDesc& _desc);
		~LiminalWindow() override;

		LiminalWindow(const LiminalWindow&) = delete;
		LiminalWindow& operator=(const LiminalWindow&) = delete;

		// Liminal 창에서 스왑체인을 만들 때 쓰는 OS의 창 핸들을 얻는다 (Windows에서는 HWND)
		static void* GetOSHandle(const Liminal::Window& _window);

		void OnUpdate() override;
		void BringToFront() override;
		void Minimize() override;
		void ToggleMaximize() override;
		void Close() override;
		bool IsMaximized() const override;

		UInt32 GetWidth() const override { return width; }
		UInt32 GetHeight() const override { return height; }
		WindowPlacement GetPlacement() const override { return placement; }
		void SetPlacement(const WindowPlacement& _placement) override;
		void SetTitle(const String& _title) override;

		bool HasCustomTitleBar() const override;
		void SetTitleBarHitTest(const TitleBarHitTestFn& _hitTestFn) override;

		void SetEventCallback(const EventCallbackFn& _callbackFn) override { eventCallback = _callbackFn; }
		void SetEventFilter(const EventFilterFn& _filterFn) override { eventFilter = _filterFn; }
		void SetVSync(bool _enabled) override { isVSync = _enabled; }
		bool IsVSync() const override { return isVSync; }

		int GetKeyState(int _key) const override { return keyStates[_key]; }
		int GetMouseState(int _button) const override { return mouseStates[_button]; }
		Vector2 GetMousePos() const override;

		void* GetNativeWindow() const override { return window; }
		void* GetOSWindow() const override { return GetOSHandle(*window); }

		void SetKeyState(int _key, int _state) override { keyStates[_key] = static_cast<UInt16>(_state); }
		bool GetIsKeyDown(int _key) const override { return keyDownChecker[_key]; }
		void SetKeyDown(int _key) override { keyDownChecker[_key] = true; }
		bool GetIsMouseDown(int _button) const override { return mouseDownChecker[_button]; }
		void SetMouseDown(int _button) override { mouseDownChecker[_button] = true; }
		void OnUpdateInputState() override;
	private:
		void HandleEvent(const Liminal::Event& _event);
		void OnKey(KeyCode _key, bool _isDown);
		void OnMouseButton(MouseCode _button, bool _isDown);
		void UpdateSize();
		void UpdatePlacement();
		WindowPlacement ReadPlacement() const;
		void Dispatch(Event&& _event);

		Liminal::Window* window = nullptr;
		UInt32 width = 0;
		UInt32 height = 0;
		WindowPlacement placement;
		bool isPlacementChanged = false;
		bool isVSync = false;

		EventCallbackFn eventCallback;
		EventFilterFn eventFilter;
		TitleBarHitTestFn titleBarHitTest;

		Array<UInt16> keyStates;
		Array<UInt16> mouseStates;
		Array<bool> keyDownChecker;
		Array<bool> mouseDownChecker;
	};
}
