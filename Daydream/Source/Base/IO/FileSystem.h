#pragma once

#include "Base/Container/Array.h"
#include "Path.h"

namespace Daydream
{
	struct FileInfo
	{
		bool isDirectory = false;
		UInt64 size = 0;            // 폴더는 0
		UInt64 lastWriteTime = 0;   // 1601년부터 센 100나노초 단위. 모든 플랫폼이 같다
	};

	struct DirectoryEntry
	{
		Path path;
		bool isDirectory = false;   // 폴더를 가리키는 심볼릭 링크도 true
		bool isLink = false;
		bool isHidden = false;      // Windows는 숨김 속성, 나머지는 이름이 '.'으로 시작하는 것
	};

	// 경로로 디스크를 다룬다. 예외를 던지지 않고, 실패하면 false나 빈 값을 돌려준다.
	// Platform이라고 적힌 함수는 Platform/OS*/에 플랫폼마다 따로 구현되어 있다.
	class FileSystem
	{
	public:
		// 없는 경로면 false. 심볼릭 링크는 가리키는 대상을 본다
		static bool GetFileInfo(const Path& _path, FileInfo& _outInfo);      // Platform

		static bool IsExist(const Path& _path);
		static bool IsFile(const Path& _path);
		static bool IsDirectory(const Path& _path);
		static UInt64 GetFileLastWriteTime(const Path& _path);

		// 폴더 바로 안의 항목들. 순서는 플랫폼마다 다르다
		static bool ReadDirectory(const Path& _dirPath, Array<DirectoryEntry>& _outEntries);   // Platform
		static Array<Path> GetDirectoryEntries(const Path& _dirPath);
		// 링크로 연결된 폴더 안으로는 들어가지 않는다
		static Array<Path> GetDirectoryEntriesRecursive(const Path& _dirPath);

		// 폴더를 고르는 화면이 시작할 곳. Windows는 드라이브마다 하나("C:/")이고 나머지는 "/" 하나다
		static Array<Path> GetRootDirectories();                             // Platform
		static Path GetHomeDirectory();                                      // Platform. 알 수 없으면 빈 경로
		static Path GetUserDataDirectory();                                  // Platform. 프로그램이 사용자마다 기억할 것을 두는 곳. 알 수 없으면 빈 경로

		// 없는 부모 폴더도 만든다. 끝났을 때 폴더가 있으면 true
		static bool MakeDirectory(const Path& _dirPath);

		static bool ReadWholeFile(const Path& _filePath, String& _outBytes);
		static bool MakeTextFile(const Path& _filePath, StringView _text);
		// 옆에 임시 파일로 다 쓴 뒤에 바꿔치기한다. 쓰다가 실패하거나 프로그램이 꺼져도 있던 파일은 그대로 남는다
		static bool ReplaceWholeFile(const Path& _filePath, StringView _bytes);

		static Path GetExecutablePath();                                     // Platform. 켜져 있는 이 프로그램의 파일. 알 수 없으면 빈 경로
		// 상대 경로가 시작하는 곳을 바꾼다. 모든 스레드에 영향을 주므로 켤 때 다른 일을 하기 전에만 부른다
		static bool SetWorkingDirectory(const Path& _dirPath);               // Platform

		static Path GetAbsolutePath(const Path& _path);                      // Platform
		// 디스크에 있는 이름 그대로의 절대 경로. 링크를 풀고 대소문자를 맞춘다. 없는 경로면 false
		static bool GetRealPath(const Path& _path, Path& _outPath);          // Platform
		// _base에서 _path로 가는 경로. 둘 다 있어야 하고, 드라이브가 다르면 false
		static bool GetRelativePath(const Path& _path, const Path& _base, Path& _outPath);

	private:
		static bool MakeSingleDirectory(const Path& _dirPath);               // Platform
		// _from의 이름을 _to로 바꾼다. 같은 폴더에 있어야 한다. _to가 있으면 없애는데, 쓰기 금지된 파일이면 실패한다
		static bool MoveOver(const Path& _from, const Path& _to);            // Platform
		static bool RemoveFile(const Path& _filePath);                       // Platform
	};
}
