#pragma once

#include <optional>

#include "Daydream/Enum/RendererEnums.h"

namespace Daydream
{
	// 명령줄에서 정한 값. 정하지 않은 것은 비어 있고, 그때는 앱이 정한 값을 쓴다
	struct EngineOptions
	{
		std::optional<RendererAPIType> rendererAPI; // --api
		std::optional<UInt32> width;                // --size
		std::optional<UInt32> height;
		std::optional<UInt32> frameCount;           // --frames
		bool isHelpRequested = false;               // --help
	};

	// 모르는 옵션이나 잘못된 값이 있으면 이유를 로그에 남기고 false를 돌려준다
	bool ParseArguments(int _count, const char* const* _arguments, EngineOptions& _outOptions);
	void PrintUsage();
}
