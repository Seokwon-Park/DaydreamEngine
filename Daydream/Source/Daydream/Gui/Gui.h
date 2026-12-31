#pragma once

#include "Base/IO/Path.h"

namespace Reverie { class Context; class DrawDataSnapshot; class LiminalPlatform; }

namespace Daydream
{
	class CommandRecorder;
	class DaydreamWindow;
	class GuiRenderer;
	class RenderDevice;
	class Renderer;
	class Swapchain;

	// ReverieGUI의 한 프레임을 만들어 렌더 스레드로 보낸다.
	// 마우스와 키보드는 이 UI가 쓰는 것만 가져오고 나머지는 엔진으로 간다.
	class Gui
	{
	public:
		Gui(DaydreamWindow& _window, RenderDevice& _device, const Path& _fontPath); // 장치는 이것보다 오래 살아야 한다
		~Gui(); // GPU가 GUI를 다 그린 뒤에 지운다

		bool IsValid() const { return guiRenderer != nullptr; } // false면 그릴 수 없다. 지우기만 한다

		Gui(const Gui&) = delete;
		Gui& operator=(const Gui&) = delete;

		Reverie::Context& GetContext() { return *context; }

		// BeginGui와 EndGui 사이에서 GetContext에 화면을 그린다
		void BeginGui(Float32 _deltaTime);
		void EndGui(CommandRecorder& _recorder, const Swapchain& _swapchain); // _swapchain은 메인 창의 것
		// EndGui에서 만든 그림을 그린다. EndGui는 렌더 타겟을 열기 전에, 이것은 연 뒤에 부른다
		void RenderGui(CommandRecorder& _recorder);
		// 메인 창 밖으로 끌어낸 창들을 저마다의 OS 창에 그린다. 메인 창의 EndFrame 뒤, Submit 전에 부른다
		void RenderDetachedWindows(Renderer& _renderer);
	private:
		// 밖으로 끌어낸 창이 쓰는 OS 창 하나. 닫히면 다음 창에 다시 쓴다
		struct DetachedTarget
		{
			UniquePtr<Swapchain> swapchain;
			UInt32 width = 0;
			UInt32 height = 0;
			bool isRevealed = false;
			bool isFailed = false;
		};

		DaydreamWindow& window;
		RenderDevice& device;

		UniquePtr<GuiRenderer> guiRenderer; // 렌더 스레드에서 쓴다
		UniquePtr<Reverie::Context> context;
		UniquePtr<Reverie::LiminalPlatform> platform; // 입력과 끌어낸 창. context를 쓰므로 먼저 지워져야 한다
		UniquePtr<Reverie::DrawDataSnapshot> snapshot; // EndGui와 RenderGui 사이에만 있다
		Array<DetachedTarget> detachedTargets; // platform의 창에 그리므로 먼저 지워져야 한다
	};
}
