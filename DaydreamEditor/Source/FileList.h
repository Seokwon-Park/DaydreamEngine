#pragma once

#include "DaydreamMath/BaseTypes.h"
#include "Base/IO/FileSystem.h"

namespace Daydream
{
	// 파일 창에서 화면을 그리지 않는 부분. Tests/IO에서 모든 플랫폼으로 테스트하므로 Base의 것만 쓴다

	struct FileFilter
	{
		String name;                // 창에 보이는 이름. "Scene"
		Array<String> extensions;   // 점까지 쓴다. ".ddscene". 비어 있으면 모든 파일

		bool Accepts(const Path& _path) const;   // 대소문자를 구분하지 않는다
	};

	struct FileListItem
	{
		Path path;
		bool isDirectory = false;
		UInt64 size = 0;            // 폴더는 0
		UInt64 lastWriteTime = 0;   // FileInfo와 같다
	};

	enum class FileOrder
	{
		Name,
		Date,
		Size,
	};

	// 폴더와 _filter에 맞는 파일. 숨긴 것은 뺀다. 순서는 정해져 있지 않다. 폴더를 읽지 못하면 false
	bool ReadFileList(const Path& _folder, const FileFilter& _filter, Array<FileListItem>& _outItems);

	// 폴더가 늘 앞에 온다. 날짜나 크기가 같으면 이름 순서다
	void SortFileList(Array<FileListItem>& _items, FileOrder _order, bool _isDescending = false);

	// 대소문자를 구분하지 않고, 숫자는 값으로 비교한다. "Scene 2"가 "Scene 10"보다 앞이다
	bool IsFileNameLess(StringView _a, StringView _b);

	// 사용자가 친 글자를 절대 경로로 바꾼다. 상대 경로는 _folder에서 시작한다. 앞뒤의 공백과 따옴표는 뺀다. 빈 글자면 빈 경로
	Path ResolveTypedPath(const Path& _folder, StringView _text);

	// 어느 플랫폼에서나 만들 수 있는 이름인가. 프로젝트를 다른 플랫폼으로 옮길 수 있어야 하므로 모두 Windows의 규칙을 따른다
	bool IsValidFileName(StringView _name);

	// _folder 안에 있으면 _folder에서 시작하는 상대 경로, 아니면 _path 그대로. 파일은 아직 없어도 된다
	Path MakeRelativeIfInside(const Path& _path, const Path& _folder);

	// _filter에 맞지 않으면 첫 확장자를 붙인다. "Level 1.5" -> "Level 1.5.ddscene"
	Path AddMissingExtension(const Path& _path, const FileFilter& _filter);

	String FormatFileSize(UInt64 _size);            // "670 B", "4.2 KB", "41 KB"
	String FormatFileTime(UInt64 _lastWriteTime);   // 이 컴퓨터의 시간대로 "2026-12-29 09:05". 0이면 빈 글자
}
