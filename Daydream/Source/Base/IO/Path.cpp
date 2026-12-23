#include "DaydreamPCH.h"
#include "Path.h"

#include "Base/Container/Array.h"
#include "Base/Unicode.h"

namespace Daydream
{
	namespace
	{
#if defined(_WIN32)
		constexpr bool HasDrives = true;
#else
		constexpr bool HasDrives = false;
#endif

		bool HasDrive(StringView _text)
		{
			if (!HasDrives || _text.Size() < 2 || _text[1] != ':') return false;
			const char letter = _text[0];
			return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
		}

		// "//server/share"
		bool IsNetworkPath(StringView _text)
		{
			return HasDrives && _text.Size() > 2 && _text[0] == '/' && _text[1] == '/';
		}
	}

	Path::Path(StringView _text) : text(_text) { CleanSeparators(); }
	Path::Path(const String& _text) : text(_text) { CleanSeparators(); }
	Path::Path(const char* _text) : text(_text) { CleanSeparators(); }

	void Path::CleanSeparators()
	{
		char* data = text.Data();
		const UInt32 size = text.Size();
		UInt32 count = 0;
		for (UInt32 i = 0; i < size; i++)
		{
			const char ch = data[i] == '\\' ? '/' : data[i];
			// Windows의 네트워크 경로는 '/' 두 개로 시작한다
			const bool isRepeated = ch == '/' && count > 0 && data[count - 1] == '/';
			if (isRepeated && !(HasDrives && count == 1)) continue;
			data[count++] = ch;
		}
		if (count != size) text.Resize(count);

		if (text.Size() > GetRootLength() && text.EndsWith("/")) text.Resize(text.Size() - 1);
	}

	UInt32 Path::GetRootLength() const
	{
		if (HasDrive(text)) return text.Size() > 2 && text[2] == '/' ? 3 : 2;
		if (IsNetworkPath(text))
		{
			const UInt32 share = text.Find("/", 2);
			if (share == String::InvalidIndex) return text.Size();
			const UInt32 end = text.Find("/", share + 1);
			return end == String::InvalidIndex ? text.Size() : end + 1;
		}
		return text.StartsWith("/") ? 1 : 0;
	}

	bool Path::IsAbsolute() const
	{
		if (HasDrive(text)) return GetRootLength() == 3;
		// Windows의 "/a"는 지금 드라이브에 따라 달라진다
		return HasDrives ? IsNetworkPath(text) : text.StartsWith("/");
	}

	Path& Path::operator/=(const Path& _other)
	{
		if (this == &_other) return *this /= Path(_other);
		if (_other.IsEmpty()) return *this;

		if (_other.GetRootLength() > 0)
		{
			// "C:/a" / "/b" -> "C:/b"
			if (HasDrive(text) && !HasDrive(_other.text) && !IsNetworkPath(_other.text))
			{
				text.Resize(2);
				text += _other.text;
				return *this;
			}
			text = _other.text;
			return *this;
		}

		const bool isDriveOnly = HasDrive(text) && text.Size() == 2;
		if (!text.IsEmpty() && !text.EndsWith("/") && !isDriveOnly) text += '/';
		text += _other.text;
		return *this;
	}

	Path Path::operator/(const Path& _other) const
	{
		Path result = *this;
		result /= _other;
		return result;
	}

	Path& Path::operator+=(StringView _text)
	{
		text += _text;
		CleanSeparators();
		return *this;
	}

	WideString Path::ToWString() const
	{
		return StringToWide(text);
	}

	StringView Path::GetFileName() const
	{
		const StringView name = text.Substring(GetRootLength());
		const UInt32 separator = name.FindLast("/");
		return separator == StringView::InvalidIndex ? name : name.Substring(separator + 1);
	}

	StringView Path::GetExtension() const
	{
		const StringView name = GetFileName();
		const UInt32 dot = name.FindLast(".");
		// ".gitignore"는 확장자가 아니라 이름이다
		if (dot == StringView::InvalidIndex || dot == 0 || name == "..") return StringView();
		return name.Substring(dot);
	}

	StringView Path::GetFileNameWithoutExt() const
	{
		const StringView name = GetFileName();
		return name.Left(name.Size() - GetExtension().Size());
	}

	Path Path::GetParentPath() const
	{
		const UInt32 root = GetRootLength();
		const UInt32 separator = text.FindLast("/");
		const UInt32 length = separator == String::InvalidIndex || separator < root ? root : separator;
		return Path(text.Substring(0, length));
	}

	Path Path::GetNormalized() const
	{
		if (IsEmpty()) return Path();

		const UInt32 root = GetRootLength();
		const bool isRooted = root > 0 && text[root - 1] != ':';

		Array<StringView> parts;
		const StringView rest = text.Substring(root);
		for (UInt32 start = 0; start < rest.Size();)
		{
			UInt32 end = rest.Find("/", start);
			if (end == StringView::InvalidIndex) end = rest.Size();
			const StringView part = rest.Substring(start, end - start);
			start = end + 1;

			if (part.IsEmpty() || part == ".") continue;
			if (part == "..")
			{
				if (!parts.IsEmpty() && parts.Last() != "..")
				{
					parts.Pop();
					continue;
				}
				if (isRooted) continue; // 루트보다 위는 없다
			}
			parts.Add(part);
		}

		Path result;
		result.text = text.Substring(0, root);
		for (UInt32 i = 0; i < parts.Size(); i++)
		{
			if (i > 0) result.text += '/';
			result.text += parts[i];
		}
		if (result.IsEmpty()) result.text = ".";
		return result;
	}
}
