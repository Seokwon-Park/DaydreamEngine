#include "FileList.h"

#include <cstdio>
#include <ctime>

#include "DreamTL/Algorithm.h"

namespace Daydream
{
	namespace
	{
		bool IsDigit(char _ch) { return _ch >= '0' && _ch <= '9'; }
		char ToLower(char _ch) { return _ch >= 'A' && _ch <= 'Z' ? static_cast<char>(_ch - 'A' + 'a') : _ch; }

		// _start부터 이어지는 숫자. 앞의 0은 뺀다. _start는 숫자 뒤로 옮긴다
		StringView TakeNumber(StringView _text, UInt32& _start)
		{
			while (_start < _text.Size() && _text[_start] == '0') _start++;
			const UInt32 begin = _start;
			while (_start < _text.Size() && IsDigit(_text[_start])) _start++;
			return _text.Substring(begin, _start - begin);
		}

		// 음수면 _a가 앞, 양수면 _b가 앞
		int CompareFileNames(StringView _a, StringView _b)
		{
			UInt32 a = 0;
			UInt32 b = 0;
			while (a < _a.Size() && b < _b.Size())
			{
				if (IsDigit(_a[a]) && IsDigit(_b[b]))
				{
					const StringView numberA = TakeNumber(_a, a);
					const StringView numberB = TakeNumber(_b, b);
					if (numberA.Size() != numberB.Size()) return numberA.Size() < numberB.Size() ? -1 : 1;
					if (const int result = numberA.Compare(numberB); result != 0) return result;
					continue;
				}
				// UTF-8은 부호 없는 바이트로 비교하면 글자 번호 순서다. 한글은 가나다순이 된다
				const UInt8 charA = static_cast<UInt8>(ToLower(_a[a++]));
				const UInt8 charB = static_cast<UInt8>(ToLower(_b[b++]));
				if (charA != charB) return charA < charB ? -1 : 1;
			}
			if (a < _a.Size()) return 1;
			if (b < _b.Size()) return -1;
			return _a.Compare(_b);   // "a1"과 "A01"처럼 여기까지 같아도 순서는 늘 같아야 한다
		}

		template<typename T>
		int CompareValues(T _a, T _b)
		{
			return _a < _b ? -1 : _a > _b ? 1 : 0;
		}
	}

	bool FileFilter::Accepts(const Path& _path) const
	{
		if (extensions.IsEmpty()) return true;
		for (const String& extension : extensions)
		{
			if (_path.GetExtension().EqualsIgnoreCase(extension)) return true;
		}
		return false;
	}

	bool ReadFileList(const Path& _folder, const FileFilter& _filter, Array<FileListItem>& _outItems)
	{
		_outItems.Clear();
		Array<DirectoryEntry> entries;
		if (!FileSystem::ReadDirectory(_folder, entries)) return false;

		for (DirectoryEntry& entry : entries)
		{
			if (entry.isHidden || (!entry.isDirectory && !_filter.Accepts(entry.path))) continue;

			FileInfo info;
			FileSystem::GetFileInfo(entry.path, info);   // 읽지 못하는 파일도 이름은 보인다
			_outItems.Add({ .path = Move(entry.path), .isDirectory = entry.isDirectory, .size = info.size, .lastWriteTime = info.lastWriteTime });
		}
		return true;
	}

	void SortFileList(Array<FileListItem>& _items, FileOrder _order, bool _isDescending)
	{
		const auto isLess = [=](const FileListItem& _a, const FileListItem& _b)
			{
				if (_a.isDirectory != _b.isDirectory) return _a.isDirectory;

				const int byName = CompareFileNames(_a.path.GetFileName(), _b.path.GetFileName());
				int result = 0;
				switch (_order)
				{
				case FileOrder::Name: result = byName; break;
				case FileOrder::Date: result = CompareValues(_a.lastWriteTime, _b.lastWriteTime); break;
				case FileOrder::Size: result = CompareValues(_a.size, _b.size); break;
				}
				if (result == 0) return byName < 0;
				return _isDescending ? result > 0 : result < 0;
			};
		DreamTL::Sort(_items.Data(), _items.Data() + _items.Size(), isLess);
	}

	bool IsFileNameLess(StringView _a, StringView _b)
	{
		return CompareFileNames(_a, _b) < 0;
	}

	Path ResolveTypedPath(const Path& _folder, StringView _text)
	{
		StringView text = _text.Trim();
		// Windows 탐색기의 "경로로 복사"는 따옴표를 붙인다
		if (text.Size() >= 2 && text.StartsWith("\"") && text.EndsWith("\"")) text = text.Substring(1, text.Size() - 2).Trim();
		if (text.IsEmpty()) return Path();

		Path path = _folder / Path(text);
		if (path.ToString().EndsWith(":")) path += "/";   // "D:"는 그 드라이브에서 마지막으로 쓴 폴더를 뜻하지만, 루트로 간다
		return FileSystem::GetAbsolutePath(path);
	}

	bool IsValidFileName(StringView _name)
	{
		if (_name.IsEmpty() || _name == "." || _name == "..") return false;
		// Windows에서 "a:b"는 오류 없이 a라는 파일에 숨은 내용을 쓴다
		if (_name.FindAnyOf("<>:\"/\\|?*") != StringView::InvalidIndex) return false;
		if (_name.EndsWith(".") || _name.EndsWith(" ")) return false;   // Windows가 말없이 떼어 낸다
		for (const char ch : _name)
		{
			if (static_cast<UInt8>(ch) < 0x20) return false;
		}

		// 확장자가 있어도 파일이 아니라 장치를 뜻한다
		const StringView base = _name.Left(_name.Find(".")).Trim();
		for (const StringView device : { "CON", "PRN", "AUX", "NUL" })
		{
			if (base.EqualsIgnoreCase(device)) return false;
		}
		const bool isPort = base.Size() == 4 && base[3] >= '1' && base[3] <= '9';
		return !(isPort && (base.Left(3).EqualsIgnoreCase("COM") || base.Left(3).EqualsIgnoreCase("LPT")));
	}

	Path MakeRelativeIfInside(const Path& _path, const Path& _folder)
	{
		Path relative;
		if (FileSystem::IsDirectory(_path))
		{
			if (!FileSystem::GetRelativePath(_path, _folder, relative)) return _path;
		}
		else
		{
			if (!FileSystem::GetRelativePath(_path.GetParentPath(), _folder, relative)) return _path;
			relative = (relative / Path(_path.GetFileName())).GetNormalized();
		}
		const bool isOutside = relative == ".." || relative.ToString().StartsWith("../");
		return isOutside ? _path : relative;
	}

	Path AddMissingExtension(const Path& _path, const FileFilter& _filter)
	{
		Path path = _path;
		if (!_filter.Accepts(_path)) path += _filter.extensions[0];
		return path;
	}

	String FormatFileSize(UInt64 _size)
	{
		constexpr const char* Units[] = { "B", "KB", "MB", "GB", "TB", "PB", "EB" };
		UInt32 unit = 0;
		Float64 size = static_cast<Float64>(_size);
		while (size >= 1023.5)   // 반올림해서 1024가 되면 다음 단위로 쓴다
		{
			size /= 1024.0;
			unit++;
		}
		char text[32];
		std::snprintf(text, sizeof(text), unit > 0 && size < 9.95 ? "%.1f %s" : "%.0f %s", size, Units[unit]);
		return text;
	}

	String FormatFileTime(UInt64 _lastWriteTime)
	{
		if (_lastWriteTime == 0) return String();
		constexpr Int64 SecondsFrom1601To1970 = 11644473600;
		const std::time_t time = static_cast<std::time_t>(static_cast<Int64>(_lastWriteTime / 10000000) - SecondsFrom1601To1970);
		std::tm local = {};
#if defined(_WIN32)
		if (localtime_s(&local, &time) != 0) return String();
#else
		if (localtime_r(&time, &local) == nullptr) return String();
#endif
		char text[32];
		std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M", &local);
		return text;
	}
}
