#include "DaydreamPCH.h"

// Linux와 Mac은 파일 함수가 같아서 구현 하나를 함께 쓴다
#if defined(__linux__) || defined(__APPLE__)

#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__APPLE__)
	#include <mach-o/dyld.h>
#endif

#include "Base/IO/File.h"
#include "Base/IO/FileSystem.h"

namespace Daydream
{
	namespace
	{
		// 1601년부터 센 100나노초 단위. Windows와 값이 같다
		UInt64 GetWriteTime(const struct stat& _info)
		{
#if defined(__APPLE__)
			const timespec time = _info.st_mtimespec;
#else
			const timespec time = _info.st_mtim;
#endif
			constexpr Int64 SecondsFrom1601To1970 = 11644473600;
			return static_cast<UInt64>((static_cast<Int64>(time.tv_sec) + SecondsFrom1601To1970) * 10000000 + time.tv_nsec / 100);
		}
	}

	bool FileSystem::GetFileInfo(const Path& _path, FileInfo& _outInfo)
	{
		struct stat info;
		if (_path.IsEmpty() || stat(_path.ToString().CStr(), &info) != 0) return false;

		_outInfo.isDirectory = S_ISDIR(info.st_mode);
		_outInfo.size = _outInfo.isDirectory ? 0 : static_cast<UInt64>(info.st_size);
		_outInfo.lastWriteTime = GetWriteTime(info);
		return true;
	}

	bool FileSystem::ReadDirectory(const Path& _dirPath, Array<DirectoryEntry>& _outEntries)
	{
		_outEntries.Clear();
		if (_dirPath.IsEmpty()) return false;
		DIR* directory = opendir(_dirPath.ToString().CStr());
		if (directory == nullptr) return false;

		while (true)
		{
			errno = 0; // 끝과 오류 모두 nullptr이라서 errno로 구분한다
			const dirent* found = readdir(directory);
			if (found == nullptr) break;

			const StringView name = found->d_name;
			if (name == "." || name == "..") continue;

			DirectoryEntry entry;
			entry.path = _dirPath / Path(name);

			unsigned char type = found->d_type;
			if (type == DT_UNKNOWN) // 종류를 알려주지 않는 파일 시스템도 있다
			{
				struct stat info;
				if (lstat(entry.path.ToString().CStr(), &info) == 0)
				{
					type = S_ISLNK(info.st_mode) ? DT_LNK : S_ISDIR(info.st_mode) ? DT_DIR : DT_REG;
				}
			}
			entry.isLink = type == DT_LNK;
			entry.isDirectory = entry.isLink ? IsDirectory(entry.path) : type == DT_DIR;
			entry.isHidden = name.StartsWith(".");
			_outEntries.Add(Move(entry));
		}

		const bool isFinished = errno == 0;
		closedir(directory);
		return isFinished;
	}

	Array<Path> FileSystem::GetRootDirectories()
	{
		Array<Path> roots;
		roots.Add("/");
		return roots;
	}

	Path FileSystem::GetHomeDirectory()
	{
		const char* home = std::getenv("HOME");
		return home != nullptr ? Path(home) : Path();
	}

	Path FileSystem::GetUserDataDirectory()
	{
#if !defined(__APPLE__)
		if (const char* config = std::getenv("XDG_CONFIG_HOME"); config != nullptr && Path(config).IsAbsolute()) return Path(config);
#endif
		const Path home = GetHomeDirectory();
		if (home.IsEmpty()) return Path();
#if defined(__APPLE__)
		return home / "Library/Application Support";
#else
		return home / ".config";
#endif
	}

	bool FileSystem::MakeSingleDirectory(const Path& _dirPath)
	{
		return mkdir(_dirPath.ToString().CStr(), 0777) == 0; // 실제 권한은 사용자의 umask가 정한다
	}

	bool FileSystem::MoveOver(const Path& _from, const Path& _to)
	{
		// rename은 _to가 쓰기 금지여도 없애고, 권한은 _from의 것을 남긴다. 그래서 먼저 확인하고 권한을 맞춘다
		struct stat info;
		if (stat(_to.ToString().CStr(), &info) == 0)
		{
			if (access(_to.ToString().CStr(), W_OK) != 0) return false;
			if (chmod(_from.ToString().CStr(), info.st_mode & 07777) != 0) return false;
		}
		return std::rename(_from.ToString().CStr(), _to.ToString().CStr()) == 0;
	}

	bool FileSystem::RemoveFile(const Path& _filePath)
	{
		return unlink(_filePath.ToString().CStr()) == 0;
	}

	Path FileSystem::GetExecutablePath()
	{
#if defined(__APPLE__)
		char link[PATH_MAX];
		uint32_t size = sizeof(link);
		if (_NSGetExecutablePath(link, &size) != 0) return Path();
#else
		const char* link = "/proc/self/exe";
#endif
		Path path;
		return GetRealPath(link, path) ? path : Path();
	}

	bool FileSystem::SetWorkingDirectory(const Path& _dirPath)
	{
		return !_dirPath.IsEmpty() && chdir(_dirPath.ToString().CStr()) == 0;
	}

	Path FileSystem::GetAbsolutePath(const Path& _path)
	{
		if (_path.IsEmpty()) return Path();
		if (_path.IsAbsolute()) return _path.GetNormalized();

		char* current = getcwd(nullptr, 0);
		if (current == nullptr) return Path();
		const Path result = (Path(current) / _path).GetNormalized();
		std::free(current);
		return result;
	}

	bool FileSystem::GetRealPath(const Path& _path, Path& _outPath)
	{
		if (_path.IsEmpty()) return false;
		char* real = realpath(_path.ToString().CStr(), nullptr);
		if (real == nullptr) return false;
		_outPath = Path(real);
		std::free(real);
		return true;
	}

	bool FileHandle::OpenForRead(const Path& _path)
	{
		Close();
		if (_path.IsEmpty()) return false;
		const int file = open(_path.ToString().CStr(), O_RDONLY | O_CLOEXEC);
		if (file < 0) return false;

		// 폴더도 열리지만 읽을 수는 없다
		struct stat info;
		if (fstat(file, &info) != 0 || S_ISDIR(info.st_mode))
		{
			close(file);
			return false;
		}
		handle = file;
		return true;
	}

	bool FileHandle::OpenForWrite(const Path& _path)
	{
		Close();
		if (_path.IsEmpty()) return false;
		handle = open(_path.ToString().CStr(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
		return IsOpened();
	}

	void FileHandle::Close()
	{
		if (!IsOpened()) return;
		close(static_cast<int>(handle));
		handle = InvalidHandle;
	}

	UInt64 FileHandle::GetSize() const
	{
		struct stat info;
		return IsOpened() && fstat(static_cast<int>(handle), &info) == 0 ? static_cast<UInt64>(info.st_size) : 0;
	}

	UInt64 FileHandle::Read(void* _data, UInt64 _size)
	{
		if (!IsOpened()) return 0;
		UInt64 total = 0;
		while (total < _size)
		{
			// Mac은 한 번에 2GB 이상 읽지 못한다
			const UInt64 left = _size - total;
			const ssize_t count = read(static_cast<int>(handle), static_cast<UInt8*>(_data) + total, left < 0x40000000 ? left : 0x40000000);
			if (count < 0 && errno == EINTR) continue;
			if (count <= 0) break;
			total += static_cast<UInt64>(count);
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
			const ssize_t count = write(static_cast<int>(handle), static_cast<const UInt8*>(_data) + total, left < 0x40000000 ? left : 0x40000000);
			if (count < 0 && errno == EINTR) continue;
			if (count <= 0) return false;
			total += static_cast<UInt64>(count);
		}
		return true;
	}

	bool FileHandle::FlushToDisk()
	{
		return IsOpened() && fsync(static_cast<int>(handle)) == 0;
	}
}

#endif
