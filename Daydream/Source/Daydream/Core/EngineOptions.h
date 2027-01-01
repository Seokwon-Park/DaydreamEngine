#pragma once

#include "Daydream/Core/WindowPlacement.h"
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
		bool isSizeSpecified = false;                          // --size를 적었다
		Optional<WindowPlacement> windowPlacement;             // 있으면 크기 대신 이 자리에 연다
		bool hasCustomTitleBar = false;                        // 앱이 제목 줄을 직접 그린다
		UInt32 frameCount = 0;                                 // --frames. 이만큼 그리고 끝낸다. 0이면 창을 닫을 때까지 그린다
		String projectPath;                                    // --project. 앱이 연다. 비어 있으면 앱이 정한다
		String scenePath;                                      // --scene. 앱이 연다. 비어 있으면 앱이 정한다
		String scriptPath;                                     // --script. 앱이 실행하고 끝낸다
		String reportPath;                                     // --report. 앱이 결과를 적는다
		String listenName;                                     // --listen. 앱이 이 이름으로 다른 프로그램의 명령을 받는다
		bool isHidden = false;                                 // --hidden. 창을 보이지 않게 연다. 저절로 끝나는 실행에서만 쓸 수 있다
		bool useRenderThread = true;                           // --no-render-thread. 끄면 메인 스레드가 그린다. 그리는 순서는 같다
		bool isHelpRequested = false;                          // --help

		// 사람 없이 켜서 저절로 끝나는 실행인지. 멈춰서 답을 기다리는 창을 띄우면 안 된다
		bool IsAutomatic() const { return frameCount > 0 || !scriptPath.IsEmpty(); }
	};

	// 모르는 옵션이나 잘못된 값이 있으면 이유를 로그에 남기고 false를 돌려준다
	bool ParseArguments(int _count, const char* const* _arguments, EngineOptions& _outOptions);
	void PrintUsage();

	StringView GetAPIName(RendererAPIType _type);   // --api에 쓰는 이름. "d3d11"
}
