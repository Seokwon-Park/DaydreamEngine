#pragma once

#include "Daydream/Enum/RendererEnums.h"

namespace Daydream
{
	// 엔진을 어떻게 켤지. 앱이 먼저 값을 정하고, ParseArguments가 명령줄에 적힌 것만 덮어쓴다
	struct EngineOptions
	{
		String windowTitle = "Daydream Engine";
		RendererAPIType rendererAPI = RendererAPIType::OpenGL; // --api
		UInt32 width = 1280;                                   // --size
		UInt32 height = 720;
		UInt32 frameCount = 0;                                 // --frames. 이만큼 그리고 끝낸다. 0이면 창을 닫을 때까지 그린다
		bool useRenderThread = true;                           // --no-render-thread. 끄면 메인 스레드가 그린다. 그리는 순서는 같다
		bool isHelpRequested = false;                          // --help
	};

	// 모르는 옵션이나 잘못된 값이 있으면 이유를 로그에 남기고 false를 돌려준다
	bool ParseArguments(int _count, const char* const* _arguments, EngineOptions& _outOptions);
	void PrintUsage();
}
