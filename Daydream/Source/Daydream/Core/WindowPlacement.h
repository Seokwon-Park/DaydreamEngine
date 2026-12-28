#pragma once

#include "Base/Base.h"

namespace Daydream
{
	// 바탕 화면에서 창이 있는 자리. 앱을 끌 때 저장했다가 켤 때 되돌린다.
	// 최대화한 창이면 원래 크기로 돌아갈 때의 자리다. 단위는 화면 픽셀이고, 테두리를 뺀 안쪽이다
	struct WindowPlacement
	{
		Int32 x = 0;
		Int32 y = 0;
		UInt32 width = 0;
		UInt32 height = 0;
		bool isMaximized = false;

		bool operator==(const WindowPlacement&) const = default;
	};
}
