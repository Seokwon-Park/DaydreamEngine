#pragma once
#include <span>

namespace Reverie
{
	class Context;
	class Win32Platform;
	struct Win32DetachedWindow;
}

namespace Daydream
{
	// 창 메시지를 GLFW보다 먼저 받아 ReverieGUI에 넘긴다. ReverieGUI가 쓴 입력은 뒤로 보내지 않는다.
	// 창의 메시지 처리 함수를 바꾸므로 창보다 먼저 지운다.
	class WindowsGuiInput
	{
	public:
		WindowsGuiInput(Reverie::Context& _context, void* _windowHandle);
		~WindowsGuiInput();

		WindowsGuiInput(const WindowsGuiInput&) = delete;
		WindowsGuiInput& operator=(const WindowsGuiInput&) = delete;

		// EndFrame 뒤에 매 프레임 부른다
		void Update();

		// 메인 창 밖으로 끌어낸 창들. Update 뒤부터 다음 프레임을 시작할 때까지 유효하다
		std::span<const Reverie::Win32DetachedWindow> GetDetachedWindows() const;
	private:
		UniquePtr<Reverie::Win32Platform> platform;
		void* windowHandle = nullptr;
	};
}
