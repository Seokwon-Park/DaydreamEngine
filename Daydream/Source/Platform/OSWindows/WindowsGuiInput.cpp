#include "DaydreamPCH.h"
#include "WindowsGuiInput.h"

#include "ReverieWin32.h"

namespace Daydream
{
	namespace
	{
		constexpr const wchar_t* PlatformProperty = L"DaydreamGuiPlatform";
		constexpr const wchar_t* NextProperty = L"DaydreamGuiNextProc";

		LRESULT CALLBACK GuiWindowProc(HWND _window, UINT _message, WPARAM _wParam, LPARAM _lParam)
		{
			auto* platform = static_cast<Reverie::Win32Platform*>(GetPropW(_window, PlatformProperty));
			const WNDPROC next = reinterpret_cast<WNDPROC>(GetPropW(_window, NextProperty));
			if (platform != nullptr)
			{
				if (const auto result = platform->HandleMessage(_window, _message, _wParam, _lParam)) return *result;
			}
			return CallWindowProcW(next, _window, _message, _wParam, _lParam);
		}
	}

	WindowsGuiInput::WindowsGuiInput(Reverie::Context& _context, void* _windowHandle)
		: platform(MakeUnique<Reverie::Win32Platform>(_context, true)), windowHandle(_windowHandle)
	{
		platform->EnableDetaching();
		const HWND window = static_cast<HWND>(windowHandle);
		SetPropW(window, PlatformProperty, platform.Get());
		SetPropW(window, NextProperty, reinterpret_cast<HANDLE>(GetWindowLongPtrW(window, GWLP_WNDPROC)));
		SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GuiWindowProc));
	}

	WindowsGuiInput::~WindowsGuiInput()
	{
		const HWND window = static_cast<HWND>(windowHandle);
		RemovePropW(window, PlatformProperty);
		// 뒤에 다른 것이 또 끼어들었으면 그대로 두고 지나가게만 한다
		if (GetWindowLongPtrW(window, GWLP_WNDPROC) == reinterpret_cast<LONG_PTR>(GuiWindowProc))
		{
			SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GetPropW(window, NextProperty)));
			RemovePropW(window, NextProperty);
		}
	}

	void WindowsGuiInput::Update(bool _imGuiWantsText)
	{
		platform->Update(static_cast<HWND>(windowHandle), _imGuiWantsText);
	}

	bool WindowsGuiInput::OwnsMouse() const
	{
		return platform->OwnsMouse();
	}

	std::span<const Reverie::Win32DetachedWindow> WindowsGuiInput::GetDetachedWindows() const
	{
		return platform->GetDetachedWindows();
	}
}
