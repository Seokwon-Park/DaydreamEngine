#pragma once

namespace Daydream
{
	// OS의 오류 창. 닫을 때까지 돌아오지 않는다. 화면을 그릴 수 없을 때만 쓴다.
	// 켜진 뒤의 실패는 에디터의 창(DialogQueue)으로 알린다
	void ShowErrorBox(const String& _title, const String& _text);
}
