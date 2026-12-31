#pragma once

namespace Daydream
{
	// 앱이 직접 그린 제목 줄에서 마우스가 있는 자리가 하는 일. 창을 옮기고 붙이는 것은 OS가 하므로 자리만 알려 준다
	enum class TitleBarArea
	{
		None,             // 앱이 마우스를 받는다
		Caption,          // 끌면 창이 움직이고, 두 번 누르면 최대화하고, 오른쪽 버튼은 창 메뉴를 연다. 앱은 마우스를 받지 않는다
		MaximizeButton,   // 앱이 마우스를 받고, Windows 11은 창 배치 메뉴도 띄운다
	};
}
