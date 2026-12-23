#include "DaydreamPCH.h"
#include "Unicode.h"

#if defined(_WIN32)
	#ifndef NOMINMAX
		#define NOMINMAX
	#endif
	#include <Windows.h>
#endif

namespace Daydream
{
	namespace
	{
		constexpr char32_t InvalidCharacter = 0xFFFD;

		// wchar_t가 2바이트인 플랫폼에서만 쓴다
		[[maybe_unused]] bool IsHighSurrogate(char32_t _ch) { return _ch >= 0xD800 && _ch < 0xDC00; }
		[[maybe_unused]] bool IsLowSurrogate(char32_t _ch) { return _ch >= 0xDC00 && _ch < 0xE000; }

		// _index에서 글자 하나를 읽고 _index를 다음 글자로 옮긴다. 잘못된 바이트면 _outIsValid가 false가 된다
		char32_t ReadCharacter(StringView _text, UInt32& _index, bool& _outIsValid)
		{
			_outIsValid = false;
			const unsigned char first = static_cast<unsigned char>(_text[_index++]);
			if (first < 0x80)
			{
				_outIsValid = true;
				return first;
			}

			UInt32 following = 0;
			char32_t result = 0;
			char32_t smallest = 0;
			if ((first & 0xE0) == 0xC0) { following = 1; result = first & 0x1F; smallest = 0x80; }
			else if ((first & 0xF0) == 0xE0) { following = 2; result = first & 0x0F; smallest = 0x800; }
			else if ((first & 0xF8) == 0xF0) { following = 3; result = first & 0x07; smallest = 0x10000; }
			else return InvalidCharacter;

			UInt32 next = _index;
			for (UInt32 i = 0; i < following; i++, next++)
			{
				if (next >= _text.Size()) return InvalidCharacter;
				const unsigned char byte = static_cast<unsigned char>(_text[next]);
				if ((byte & 0xC0) != 0x80) return InvalidCharacter;
				result = (result << 6) | (byte & 0x3F);
			}
			// 같은 글자를 필요보다 길게 쓴 것과 유니코드 범위를 넘는 것은 잘못된 값이다
			if (result < smallest || result > 0x10FFFF) return InvalidCharacter;

			_index = next;
			_outIsValid = true;
			return result;
		}

		void AppendCharacter(String& _out, char32_t _ch)
		{
			if (_ch < 0x80)
			{
				_out.Append(static_cast<char>(_ch));
			}
			else if (_ch < 0x800)
			{
				_out.Append(static_cast<char>(0xC0 | (_ch >> 6)));
				_out.Append(static_cast<char>(0x80 | (_ch & 0x3F)));
			}
			else if (_ch < 0x10000)
			{
				_out.Append(static_cast<char>(0xE0 | (_ch >> 12)));
				_out.Append(static_cast<char>(0x80 | ((_ch >> 6) & 0x3F)));
				_out.Append(static_cast<char>(0x80 | (_ch & 0x3F)));
			}
			else
			{
				_out.Append(static_cast<char>(0xF0 | (_ch >> 18)));
				_out.Append(static_cast<char>(0x80 | ((_ch >> 12) & 0x3F)));
				_out.Append(static_cast<char>(0x80 | ((_ch >> 6) & 0x3F)));
				_out.Append(static_cast<char>(0x80 | (_ch & 0x3F)));
			}
		}
	}

	WideString StringToWide(StringView _text)
	{
		WideString result;
		result.reserve(_text.Size());
		for (UInt32 i = 0; i < _text.Size();)
		{
			bool isValid = false;
			const char32_t ch = ReadCharacter(_text, i, isValid);
			if constexpr (sizeof(wchar_t) == 2)
			{
				if (ch >= 0x10000)
				{
					result.push_back(static_cast<wchar_t>(0xD800 + ((ch - 0x10000) >> 10)));
					result.push_back(static_cast<wchar_t>(0xDC00 + ((ch - 0x10000) & 0x3FF)));
					continue;
				}
			}
			result.push_back(static_cast<wchar_t>(ch));
		}
		return result;
	}

	bool IsValidUtf8(StringView _text)
	{
		for (UInt32 i = 0; i < _text.Size();)
		{
			bool isValid = false;
			ReadCharacter(_text, i, isValid);
			if (!isValid) return false;
		}
		return true;
	}

	String SystemEncodingToString([[maybe_unused]] StringView _text)
	{
#if defined(_WIN32)
		const int size = static_cast<int>(_text.Size());
		const int length = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, _text.Data(), size, nullptr, 0);
		if (length <= 0) return String();

		WideString wide(static_cast<size_t>(length), L'\0');
		MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, _text.Data(), size, wide.data(), length);
		return WideToString(wide.c_str(), wide.size());
#else
		return String();
#endif
	}

	String WideToString(const wchar_t* _text, size_t _length)
	{
		String result;
		result.Reserve(static_cast<UInt32>(_length));
		for (size_t i = 0; i < _length; i++)
		{
			char32_t ch = static_cast<char32_t>(_text[i]);
			if constexpr (sizeof(wchar_t) == 2)
			{
				ch &= 0xFFFF;
				if (IsHighSurrogate(ch) && i + 1 < _length && IsLowSurrogate(static_cast<char32_t>(_text[i + 1]) & 0xFFFF))
				{
					ch = 0x10000 + ((ch - 0xD800) << 10) + ((static_cast<char32_t>(_text[++i]) & 0xFFFF) - 0xDC00);
				}
				// Windows는 짝이 없는 서로게이트가 든 파일 이름도 허용한다. 3바이트로 그대로 옮겨서
				// StringToWide로 되돌렸을 때 같은 이름이 나오게 한다
			}
			AppendCharacter(result, ch <= 0x10FFFF ? ch : InvalidCharacter);
		}
		return result;
	}
}
