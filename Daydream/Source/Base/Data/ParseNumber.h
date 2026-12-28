#pragma once

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <version>

#include "Base/Wrappers.h"

namespace Daydream
{
	// _text must be a decimal number like -1.5e3 and nothing else. False if it is too big for a Float64.
	inline bool ParseNumber(StringView _text, Float64& _outNumber)
	{
#if defined(__cpp_lib_to_chars)
		const char* end = _text.Data() + _text.Size();
		const auto [parsedEnd, errorCode] = std::from_chars(_text.Data(), end, _outNumber);
		return errorCode == std::errc() && parsedEnd == end;
#else
		// The standard library of Xcode has no from_chars for floating point numbers
		_outNumber = std::strtod(String(_text).CStr(), nullptr);
		return std::isfinite(_outNumber);
#endif
	}
}
