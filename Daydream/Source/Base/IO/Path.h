#pragma once

#include "Base/WideString.h"
#include "Base/Wrappers.h"

namespace Daydream
{
	// 경로 글자만 다룬다. 디스크를 확인하는 일은 FileSystem이 한다.
	// 항상 UTF-8이고 구분자는 항상 '/'다. '\'와 겹친 '/'는 '/' 하나로, 끝의 '/'는 없애서 저장한다.
	class Path
	{
	public:
		Path() = default;
		Path(StringView _text);
		Path(const String& _text);
		Path(const char* _text);

		// "Asset" / "a.png" -> "Asset/a.png". 오른쪽이 절대 경로면 오른쪽만 남는다
		Path operator/(const Path& _other) const;
		Path& operator/=(const Path& _other);
		// 구분자 없이 뒤에 붙인다. "a.png" += ".ddmeta" -> "a.png.ddmeta"
		Path& operator+=(StringView _text);

		// 대소문자를 구분하고, 글자가 같은지만 본다
		bool operator==(const Path& _other) const { return text == _other.text; }

		const String& ToString() const { return text; }
		// wchar_t를 받는 운영체제나 라이브러리에 넘길 때만 쓴다. 구분자는 '/' 그대로다
		WideString ToWString() const;

		// 아래 셋은 이 Path 안을 가리킨다. Path가 사라진 뒤에도 쓰려면 String에 담을 것
		StringView GetFileName() const;             // "Asset/wood.png" -> "wood.png"
		StringView GetFileNameWithoutExt() const;   // "Asset/wood.png" -> "wood"
		StringView GetExtension() const;            // "Asset/wood.png" -> ".png", ".gitignore" -> ""

		Path GetParentPath() const;                 // "Asset/wood.png" -> "Asset", "Asset" -> ""
		Path GetNormalized() const;                 // "Asset/./a/../b" -> "Asset/b", "a/.." -> "."

		bool IsEmpty() const { return text.IsEmpty(); }
		bool IsAbsolute() const;

	private:
		void CleanSeparators();
		// 루트의 길이. "/" -> 1, Windows에서는 "C:/" -> 3, "C:" -> 2, "//server/share/" -> 전체
		UInt32 GetRootLength() const;

		String text;
	};
}
