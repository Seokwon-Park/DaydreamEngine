#pragma once

#include "Base/Wrappers.h"

namespace Daydream
{
	// 엔진의 String은 UTF-8이다. wchar_t를 받는 운영체제나 라이브러리에 넘길 때만 바꾼다.
	// wchar_t는 Windows에서 UTF-16, Linux와 Mac에서 UTF-32다.
	// 잘못된 바이트는 U+FFFD(물음표 글자)가 된다. 예외는 나지 않는다.
	WideString StringToWide(StringView _text);
	String WideToString(const wchar_t* _text, size_t _length);
}
