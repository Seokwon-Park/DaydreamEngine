#pragma once

#include "Base/Container/Array.h"

namespace Daydream
{
	// wchar_t를 받는 운영체제나 라이브러리에 넘길 때만 쓴다. 비교하거나 자르고 붙이는 일은 String으로 한 뒤
	// StringToWide로 바꿀 것
	class WideString
	{
	public:
		WideString() = default;
		// 0으로 채운 _size 글자. 운영체제가 써 줄 버퍼로 쓴다
		explicit WideString(UInt32 _size) { Resize(_size); }

		// 비어 있어도 nullptr이 아니라 L""이다
		[[nodiscard]] const wchar_t* CStr() const { return characters.IsEmpty() ? L"" : characters.Data(); }
		// 비어 있으면 nullptr이다. 끝의 0은 바꾸지 말 것
		[[nodiscard]] wchar_t* Data() { return characters.Data(); }
		// 끝의 0은 빼고 센다
		[[nodiscard]] UInt32 Size() const { return characters.IsEmpty() ? 0 : characters.Size() - 1; }

		void Reserve(UInt32 _capacity) { characters.Reserve(_capacity + 1); }

		void Append(wchar_t _ch)
		{
			if (characters.IsEmpty()) characters.Add(_ch);
			else characters.Last() = _ch;
			characters.Add(L'\0');
		}

		// 늘어난 부분은 0으로 채운다
		void Resize(UInt32 _size)
		{
			characters.Resize(_size + 1, L'\0');
			characters.Last() = L'\0';
		}

	private:
		Array<wchar_t> characters; // 비었거나, 늘 0으로 끝난다
	};
}
