#pragma once

#include "DaydreamMath/BaseTypes.h"
#include "Base/Container/Array.h"
#include "Base/Data/DataValue.h"
#include "Base/IO/Path.h"

namespace Daydream
{
	// 열었던 프로젝트들. 프로젝트가 아니라 사용자마다 하나 있고, 화면을 모르므로 Tests/IO에서 테스트한다
	struct RecentProjects
	{
		static constexpr UInt32 MaxCount = 20;   // 넘으면 오래된 것부터 버린다

		Array<Path> folders;     // 마지막에 연 것이 맨 앞이다. 절대 경로
		Path newProjectFolder;   // 마지막으로 새 프로젝트를 만든 곳

		void Add(const Path& _folder);      // 이미 있으면 맨 앞으로 옮긴다
		void Remove(const Path& _folder);   // 목록에서만 뺀다
	};

	DataValue WriteRecentProjects(const RecentProjects& _projects);
	RecentProjects ReadRecentProjects(const DataValue& _data);   // 쓸 수 없는 값은 건너뛴다

	Path GetRecentProjectsPath();   // 사용자 폴더의 Daydream/Projects.json. 알 수 없으면 빈 경로
	// 파일이 없으면 빈 목록이고 성공이다. 실패하면 이유를 _outError에 넣고 _outProjects는 그대로 둔다
	bool LoadRecentProjects(const Path& _file, RecentProjects& _outProjects, String& _outError);
	bool SaveRecentProjects(const Path& _file, const RecentProjects& _projects, String& _outError);
}
