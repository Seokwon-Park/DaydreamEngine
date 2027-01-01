#include "DaydreamPCH.h"

#if defined(_WIN32)

#ifndef NOMINMAX
	#define NOMINMAX
#endif
#include <Windows.h>

#include "Base/IO/File.h"
#include "Base/IO/FileSystem.h"
#include "Base/Unicode.h"

namespace Daydream
{
	namespace
	{
		constexpr DWORD ShareAll = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

		WideString GetFullPath(const WideString& _path)
		{
			const DWORD needed = GetFullPathNameW(_path.CStr(), 0, nullptr, nullptr);
			WideString result(needed);
			const DWORD length = needed > 0 ? GetFullPathNameW(_path.CStr(), needed, result.Data(), nullptr) : 0;
			result.Resize(length < needed ? length : 0);
			return result;
		}

		// Windows API는 260자보다 긴 경로를 받지 않는다. "\\?\"를 붙인 절대 경로는 받는다
		WideString ToNativePath(const Path& _path)
		{
			const WideString path = _path.ToWString();
			// 폴더는 안에 만들 8.3 형식 이름 12자까지 더해 260자를 넘으면 안 된다
			if (path.Size() < MAX_PATH - 12 && _path.IsAbsolute()) return path;

			const WideString fullPath = GetFullPath(path);
			if (fullPath.Size() < MAX_PATH - 12) return path;

			const String full = WideToString(fullPath.CStr(), fullPath.Size());
			if (full.StartsWith("\\\\?\\")) return path;
			if (full.StartsWith("\\\\")) return StringToWide("\\\\?\\UNC\\" + String(full.Substring(2)));
			return StringToWide("\\\\?\\" + full);
		}

		// 환경 변수에 적힌 경로. 없으면 빈 경로
		Path ReadPathVariable(const wchar_t* _name)
		{
			const DWORD needed = GetEnvironmentVariableW(_name, nullptr, 0);
			WideString value(needed);
			const DWORD length = needed > 0 ? GetEnvironmentVariableW(_name, value.Data(), needed) : 0;
			if (length == 0 || length >= needed) return Path();
			return Path(WideToString(value.CStr(), length));
		}

		UInt64 Combine(DWORD _high, DWORD _low)
		{
			return (static_cast<UInt64>(_high) << 32) | _low;
		}

		// 폴더도 열 수 있다. 읽기 권한 없이 정보만 볼 때 쓴다
		HANDLE OpenForInfo(const WideString& _path)
		{
			return CreateFileW(_path.CStr(), FILE_READ_ATTRIBUTES, ShareAll, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
		}

		HANDLE ToHandle(Int64 _handle)
		{
			return reinterpret_cast<HANDLE>(static_cast<intptr_t>(_handle));
		}
	}

	bool FileSystem::GetFileInfo(const Path& _path, FileInfo& _outInfo)
	{
		if (_path.IsEmpty()) return false;
		const WideString path = ToNativePath(_path);

		WIN32_FILE_ATTRIBUTE_DATA data;
		if (!GetFileAttributesExW(path.CStr(), GetFileExInfoStandard, &data)) return false;

		if (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
		{
			// 위의 정보는 링크 자신의 것이므로, 열어서 대상의 정보를 본다
			const HANDLE file = OpenForInfo(path);
			if (file == INVALID_HANDLE_VALUE) return false;
			BY_HANDLE_FILE_INFORMATION target;
			const bool hasInfo = GetFileInformationByHandle(file, &target);
			CloseHandle(file);
			if (!hasInfo) return false;

			data.dwFileAttributes = target.dwFileAttributes;
			data.nFileSizeHigh = target.nFileSizeHigh;
			data.nFileSizeLow = target.nFileSizeLow;
			data.ftLastWriteTime = target.ftLastWriteTime;
		}

		_outInfo.isDirectory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
		_outInfo.size = _outInfo.isDirectory ? 0 : Combine(data.nFileSizeHigh, data.nFileSizeLow);
		_outInfo.lastWriteTime = Combine(data.ftLastWriteTime.dwHighDateTime, data.ftLastWriteTime.dwLowDateTime);
		return true;
	}

	bool FileSystem::ReadDirectory(const Path& _dirPath, Array<DirectoryEntry>& _outEntries)
	{
		_outEntries.Clear();
		if (_dirPath.IsEmpty()) return false;

		const WideString pattern = ToNativePath(_dirPath / "*");
		WIN32_FIND_DATAW data;
		const HANDLE find = FindFirstFileExW(pattern.CStr(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, 0);
		// 드라이브의 루트가 비어 있으면 "."도 없어서 파일을 찾지 못한다
		if (find == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND && IsDirectory(_dirPath);

		do
		{
			const String name = WideToString(data.cFileName, wcslen(data.cFileName));
			if (name == "." || name == "..") continue;

			DirectoryEntry entry;
			entry.path = _dirPath / Path(name);
			entry.isDirectory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
			// 클라우드에만 있는 파일도 REPARSE_POINT라서 종류까지 확인한다
			entry.isLink = (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0
				&& (data.dwReserved0 == IO_REPARSE_TAG_SYMLINK || data.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT);
			entry.isHidden = (data.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0;
			_outEntries.Add(Move(entry));
		} while (FindNextFileW(find, &data));

		const bool isFinished = GetLastError() == ERROR_NO_MORE_FILES;
		FindClose(find);
		return isFinished;
	}

	Array<Path> FileSystem::GetRootDirectories()
	{
		Array<Path> roots;
		const DWORD drives = GetLogicalDrives();
		for (UInt32 i = 0; i < 26; i++)
		{
			const char root[] = { static_cast<char>('A' + i), ':', '/', '\0' };
			if (drives & (1u << i)) roots.Add(Path(root));
		}
		return roots;
	}

	Path FileSystem::GetHomeDirectory()
	{
		return ReadPathVariable(L"USERPROFILE");
	}

	Path FileSystem::GetUserDataDirectory()
	{
		return ReadPathVariable(L"LOCALAPPDATA");
	}

	bool FileSystem::MakeSingleDirectory(const Path& _dirPath)
	{
		return CreateDirectoryW(ToNativePath(_dirPath).CStr(), nullptr);
	}

	bool FileSystem::MoveOver(const Path& _from, const Path& _to)
	{
		return MoveFileExW(ToNativePath(_from).CStr(), ToNativePath(_to).CStr(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
	}

	bool FileSystem::RemoveFile(const Path& _filePath)
	{
		return DeleteFileW(ToNativePath(_filePath).CStr());
	}

	Path FileSystem::GetExecutablePath()
	{
		constexpr DWORD MaxLength = 32768;   // Windows의 경로는 이보다 길 수 없다
		for (DWORD size = MAX_PATH; size <= MaxLength; size *= 2)
		{
			WideString path(size);
			const DWORD length = GetModuleFileNameW(nullptr, path.Data(), size);
			if (length == 0) return Path();
			if (length < size) return Path(WideToString(path.CStr(), length));   // 모자라면 잘라서 size를 돌려준다
		}
		return Path();
	}

	bool FileSystem::SetWorkingDirectory(const Path& _dirPath)
	{
		return !_dirPath.IsEmpty() && SetCurrentDirectoryW(_dirPath.ToWString().CStr());
	}

	Path FileSystem::GetAbsolutePath(const Path& _path)
	{
		if (_path.IsEmpty()) return Path();
		const WideString full = GetFullPath(_path.ToWString());
		return Path(WideToString(full.CStr(), full.Size()));
	}

	bool FileSystem::GetRealPath(const Path& _path, Path& _outPath)
	{
		if (_path.IsEmpty()) return false;
		const HANDLE file = OpenForInfo(ToNativePath(_path));
		if (file == INVALID_HANDLE_VALUE) return false;

		// 처음 부르면 끝의 0까지 포함한 길이를, 다시 부르면 0을 뺀 길이를 돌려준다
		const DWORD needed = GetFinalPathNameByHandleW(file, nullptr, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
		WideString buffer(needed);
		const DWORD length = needed > 0 ? GetFinalPathNameByHandleW(file, buffer.Data(), needed, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS) : 0;
		CloseHandle(file);
		if (length == 0 || length >= needed) return false;

		const String real = WideToString(buffer.CStr(), length);
		if (real.StartsWith("\\\\?\\UNC\\")) _outPath = Path("\\\\" + String(real.Substring(8)));
		else if (real.StartsWith("\\\\?\\")) _outPath = Path(real.Substring(4));
		else _outPath = Path(real);
		return true;
	}

	bool FileHandle::OpenForRead(const Path& _path)
	{
		Close();
		if (_path.IsEmpty()) return false;
		const HANDLE file = CreateFileW(ToNativePath(_path).CStr(), GENERIC_READ, ShareAll, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		handle = static_cast<Int64>(reinterpret_cast<intptr_t>(file));
		return IsOpened();
	}

	bool FileHandle::OpenForWrite(const Path& _path)
	{
		Close();
		if (_path.IsEmpty()) return false;
		const HANDLE file = CreateFileW(ToNativePath(_path).CStr(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		handle = static_cast<Int64>(reinterpret_cast<intptr_t>(file));
		return IsOpened();
	}

	void FileHandle::Close()
	{
		if (!IsOpened()) return;
		CloseHandle(ToHandle(handle));
		handle = InvalidHandle;
	}

	UInt64 FileHandle::GetSize() const
	{
		LARGE_INTEGER size;
		return IsOpened() && GetFileSizeEx(ToHandle(handle), &size) ? static_cast<UInt64>(size.QuadPart) : 0;
	}

	UInt64 FileHandle::Read(void* _data, UInt64 _size)
	{
		if (!IsOpened()) return 0;
		UInt64 total = 0;
		while (total < _size)
		{
			// 한 번에 DWORD만큼만 읽을 수 있다
			const UInt64 left = _size - total;
			const DWORD request = left < 0x40000000 ? static_cast<DWORD>(left) : 0x40000000;
			DWORD count = 0;
			if (!::ReadFile(ToHandle(handle), static_cast<UInt8*>(_data) + total, request, &count, nullptr) || count == 0) break;
			total += count;
		}
		return total;
	}

	bool FileHandle::Write(const void* _data, UInt64 _size)
	{
		if (!IsOpened()) return false;
		UInt64 total = 0;
		while (total < _size)
		{
			const UInt64 left = _size - total;
			const DWORD request = left < 0x40000000 ? static_cast<DWORD>(left) : 0x40000000;
			DWORD count = 0;
			if (!::WriteFile(ToHandle(handle), static_cast<const UInt8*>(_data) + total, request, &count, nullptr) || count == 0) return false;
			total += count;
		}
		return true;
	}

	bool FileHandle::FlushToDisk()
	{
		return IsOpened() && FlushFileBuffers(ToHandle(handle));
	}
}

#endif
