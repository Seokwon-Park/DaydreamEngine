#include "DaydreamPCH.h"

#if defined(_WIN32)

#ifndef NOMINMAX
	#define NOMINMAX
#endif
#include <Windows.h>

#include "Base/Unicode.h"

namespace Daydream
{
	String SystemEncodingToString(StringView _text)
	{
		const int size = static_cast<int>(_text.Size());
		const int length = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, _text.Data(), size, nullptr, 0);
		if (length <= 0) return String();

		WideString wide(static_cast<UInt32>(length));
		MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, _text.Data(), size, wide.Data(), length);
		return WideToString(wide.CStr(), wide.Size());
	}
}

#endif
