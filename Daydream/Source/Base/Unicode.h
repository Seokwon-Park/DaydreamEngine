#pragma once

#include "Base/WideString.h"
#include "Base/Wrappers.h"

namespace Daydream
{
	// 엔진의 String은 UTF-8이다. wchar_t를 받는 운영체제나 라이브러리에 넘길 때만 바꾼다.
	// wchar_t는 Windows에서 UTF-16, Linux와 Mac에서 UTF-32다.
	// 잘못된 바이트는 U+FFFD(물음표 글자)가 된다. 예외는 나지 않는다.
	WideString StringToWide(StringView _text);
	String WideToString(const wchar_t* _text, size_t _length);

	bool IsValidUtf8(StringView _text);

	// 한글 Windows의 CP949처럼 컴퓨터에 설정된 옛 인코딩으로 쓴 글자를 읽는다.
	// 그 인코딩으로 읽을 수 없거나 Windows가 아니면 빈 문자열이다
	String SystemEncodingToString(StringView _text);
}
