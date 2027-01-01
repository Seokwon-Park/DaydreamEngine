#pragma once

#include "DaydreamMath/BaseTypes.h"
#include "Base/IO/Path.h"

namespace Daydream
{
	// 셰이더, 글꼴처럼 엔진이 늘 쓰는 파일이 있는 폴더 "Daydream/Asset"을 찾는다. 프로젝트의 Asset과는 다른 곳이다.
	// _start에서 부모 폴더로 올라가며 찾는다. 실행 파일의 경로를 넘기면 어느 폴더에서 켜도 같은 곳을 찾는다. 없으면 false
	bool FindEngineAssetFolder(const Path& _start, Path& _outFolder);
}
