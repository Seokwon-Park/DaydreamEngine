#pragma once

#include "Daydream/Project/Project.h"

namespace Daydream
{
	// _parentFolder 안에 _name 폴더와 프로젝트를 만든다. _parentFolder가 없으면 함께 만든다.
	// 같은 이름의 폴더가 있으면 비어 있을 때만 쓴다. 실패하면 이유를 _outError에 넣고 _outProject는 그대로 둔다
	bool CreateProject(const Path& _parentFolder, StringView _name, Project& _outProject, String& _outError);
}
