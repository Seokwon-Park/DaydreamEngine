#pragma once

#include "DaydreamMath/BaseTypes.h"
#include "Base/Wrappers.h"
#include "Base/Data/DataValue.h"
#include "Base/IO/Path.h"

namespace Daydream
{
	// 게임 하나의 파일이 모두 들어 있는 폴더. "Room.ddproj"가 있는 폴더가 프로젝트이고, 이름은 "Room"이다.
	//
	//   Room/
	//     Room.ddproj   { "version": 1 }
	//     Asset/        에셋과 씬
	//     Saved/        에디터가 기억하는 것. 지워도 된다
	//
	// 이름을 파일 안에 적지 않으므로 .ddproj의 이름만 바꾸면 프로젝트의 이름이 바뀐다
	struct Project
	{
		String name;
		Path folder;   // 절대 경로

		Path GetFilePath() const;      // "C:/Games/Room/Room.ddproj"
		Path GetAssetFolder() const;   // 비어 있으면 git이 남기지 않으므로 없을 수도 있다
	};

	bool IsProjectFile(const Path& _path);   // 확장자만 본다

	DataValue WriteProject();
	bool ReadProject(const DataValue& _data, String& _outError);

	// 프로젝트 폴더나 .ddproj 파일을 받는다. 실패하면 이유를 _outError에 넣고 _outProject는 그대로 둔다
	bool OpenProject(const Path& _path, Project& _outProject, String& _outError);
}
