#include "DaydreamPCH.h"
#include "EngineFolder.h"

#include "Base/IO/FileSystem.h"

namespace Daydream
{
	bool FindEngineAssetFolder(const Path& _start, Path& _outFolder)
	{
		Path folder = _start;
		while (!folder.IsEmpty())
		{
			const Path candidate = folder / "Daydream/Asset";
			// 빌드 결과를 두는 폴더에도 Daydream이 있어서 안까지 본다
			if (FileSystem::IsDirectory(candidate / "Shader"))
			{
				_outFolder = candidate;
				return true;
			}

			const Path parent = folder.GetParentPath();
			if (parent == folder) break;
			folder = parent;
		}
		return false;
	}
}
