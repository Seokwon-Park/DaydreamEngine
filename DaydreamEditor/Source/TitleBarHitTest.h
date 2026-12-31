#pragma once

#include "Daydream/Core/TitleBarArea.h"
#include "ReverieGUI/Context.h"

namespace Daydream
{
	// 제목 줄의 상자 두 개의 자리로 _position(화면 픽셀)이 하는 일을 정한다. 마지막으로 끝난 프레임의 화면으로 따진다.
	// 메뉴나 대화 상자가 떠 있거나 떠 있는 패널이 가린 자리면 None이다. OS가 가져가면 그것을 누를 수 없다
	TitleBarArea FindTitleBarArea(const Reverie::Context& _gui, Reverie::WidgetId _caption, Reverie::WidgetId _maximizeButton, Reverie::Vec2 _position);
}
