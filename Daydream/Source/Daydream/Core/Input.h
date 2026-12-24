#pragma once

#include "KeyCodes.h"
#include "MouseCodes.h"

namespace Daydream
{
	class DaydreamWindow;

	// 창 하나의 키보드와 마우스 상태를 읽는다. 창보다 오래 갖고 있으면 안 된다
	class Input
	{
	public:
		explicit Input(DaydreamWindow& _window);

		// 누른 순간에 한 번만 true다. 이미 읽었다고 창에 표시하므로 const가 아니다
		bool GetKeyDown(KeyCode _key);
		bool GetKeyPressed(KeyCode _key) const;
		bool GetKeyUp(KeyCode _key) const;

		bool GetMouseDown(MouseCode _button);
		bool GetMousePressed(MouseCode _button) const;
		bool GetMouseReleased(MouseCode _button) const;

		Pair<Float32, Float32> GetMousePosition() const;
		Float32 GetMouseX() const;
		Float32 GetMouseY() const;
	private:
		DaydreamWindow& window;
	};
}
