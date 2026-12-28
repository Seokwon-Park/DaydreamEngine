#include "DaydreamPCH.h"
#include "FileSystem.h"

#include "Base/IO/File.h"

namespace Daydream
{
	namespace
	{
		void AddEntriesRecursive(const Path& _dirPath, Array<Path>& _outPaths)
		{
			Array<DirectoryEntry> entries;
			if (!FileSystem::ReadDirectory(_dirPath, entries)) return;

			for (const DirectoryEntry& entry : entries)
			{
				_outPaths.Add(entry.path);
				if (entry.isDirectory && !entry.isLink) AddEntriesRecursive(entry.path, _outPaths);
			}
		}

		// 루트 다음부터 '/'로 나눈다
		Array<StringView> SplitPath(const Path& _path)
		{
			Array<StringView> parts;
			const StringView text = _path.ToString();
			for (UInt32 start = 0; start < text.Size();)
			{
				UInt32 end = text.Find("/", start);
				if (end == StringView::InvalidIndex) end = text.Size();
				if (end > start) parts.Add(text.Substring(start, end - start));
				start = end + 1;
			}
			return parts;
		}
	}

	bool FileSystem::IsExist(const Path& _path)
	{
		FileInfo info;
		return GetFileInfo(_path, info);
	}

	bool FileSystem::IsFile(const Path& _path)
	{
		FileInfo info;
		return GetFileInfo(_path, info) && !info.isDirectory;
	}

	bool FileSystem::IsDirectory(const Path& _path)
	{
		FileInfo info;
		return GetFileInfo(_path, info) && info.isDirectory;
	}

	UInt64 FileSystem::GetFileLastWriteTime(const Path& _path)
	{
		FileInfo info;
		if (!GetFileInfo(_path, info) || info.isDirectory)
		{
			DAYDREAM_CORE_WARN("GetFileLastWriteTime failed: {0} is not a file.", _path.ToString());
			return 0;
		}
		return info.lastWriteTime;
	}

	Array<Path> FileSystem::GetDirectoryEntries(const Path& _dirPath)
	{
		Array<Path> paths;
		Array<DirectoryEntry> entries;
		if (!ReadDirectory(_dirPath, entries))
		{
			DAYDREAM_CORE_WARN("GetDirectoryEntries failed: {0} is not a valid directory.", _dirPath.ToString());
			return paths;
		}

		paths.Reserve(entries.Size());
		for (DirectoryEntry& entry : entries) paths.Add(Move(entry.path));
		return paths;
	}

	Array<Path> FileSystem::GetDirectoryEntriesRecursive(const Path& _dirPath)
	{
		Array<Path> paths;
		if (!IsDirectory(_dirPath))
		{
			DAYDREAM_CORE_WARN("GetDirectoryEntriesRecursive failed: {0} is not a valid directory.", _dirPath.ToString());
			return paths;
		}
		AddEntriesRecursive(_dirPath, paths);
		return paths;
	}

	bool FileSystem::MakeDirectory(const Path& _dirPath)
	{
		if (_dirPath.IsEmpty()) return false;
		if (IsDirectory(_dirPath)) return true;

		const Path parent = _dirPath.GetParentPath();
		if (!parent.IsEmpty() && !(parent == _dirPath) && !MakeDirectory(parent)) return false;

		// 그 사이에 다른 프로그램이 만들었어도 성공이다
		return MakeSingleDirectory(_dirPath) || IsDirectory(_dirPath);
	}

	bool FileSystem::ReadWholeFile(const Path& _filePath, String& _outBytes)
	{
		_outBytes.Clear();
		FileHandle file;
		if (!file.OpenForRead(_filePath)) return false;

		const UInt64 size = file.GetSize();
		if (size >= String::InvalidIndex) return false;

		_outBytes.Resize(static_cast<UInt32>(size));
		if (file.Read(_outBytes.Data(), size) == size) return true;

		_outBytes.Clear();
		return false;
	}

	bool FileSystem::MakeTextFile(const Path& _filePath, StringView _text)
	{
		FileHandle file;
		// 디렉토리가 없거나 권한이 없으면 실패함
		if (!file.OpenForWrite(_filePath) || !file.Write(_text.Data(), _text.Size()))
		{
			DAYDREAM_CORE_ERROR("Failed to write text file: {0}", _filePath.ToString());
			return false;
		}
		return true;
	}

	bool FileSystem::ReplaceWholeFile(const Path& _filePath, StringView _bytes)
	{
		// 링크면 링크가 아니라 가리키는 파일을 바꾼다
		Path target;
		if (!GetRealPath(_filePath, target)) target = _filePath;

		Path temporary = target;
		temporary += ".tmp";

		FileHandle file;
		const bool isWritten = file.OpenForWrite(temporary) && file.Write(_bytes.Data(), _bytes.Size()) && file.FlushToDisk();
		file.Close();
		if (isWritten && MoveOver(temporary, target)) return true;

		RemoveFile(temporary);
		DAYDREAM_CORE_ERROR("Failed to write file: {0}", _filePath.ToString());
		return false;
	}

	bool FileSystem::GetRelativePath(const Path& _path, const Path& _base, Path& _outPath)
	{
		Path path;
		Path base;
		if (!GetRealPath(_path, path) || !GetRealPath(_base, base)) return false;

		const Array<StringView> pathParts = SplitPath(path);
		const Array<StringView> baseParts = SplitPath(base);

		UInt32 common = 0;
		while (common < pathParts.Size() && common < baseParts.Size() && pathParts[common] == baseParts[common]) common++;
#if defined(_WIN32)
		// 드라이브나 네트워크 서버가 다르다
		if (common == 0) return false;
#endif

		Path result;
		for (UInt32 i = common; i < baseParts.Size(); i++) result /= "..";
		for (UInt32 i = common; i < pathParts.Size(); i++) result /= Path(pathParts[i]);
		_outPath = result.IsEmpty() ? Path(".") : result;
		return true;
	}
}
