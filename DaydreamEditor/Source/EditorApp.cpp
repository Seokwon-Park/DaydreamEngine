#include <Daydream.h>

#include "Editor.h"

int main(int argc, char** argv)
{
	using namespace Daydream;

	// 지우지 않은 메모리가 있으면 끝날 때 디버거의 출력 창에 알린다
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
	Logger::Init();

	EngineOptions options;
	options.windowTitle = "Daydream Engine Editor";
	if (!ParseArguments(argc, argv, options)) return 2;
	if (options.isHelpRequested)
	{
		PrintUsage();
		return 0;
	}

	ConsolePanel consolePanel; // 엔진이 시작하면서 남기는 로그도 받을 수 있게 먼저 만든다

	Engine engine;
	if (!engine.Start(options)) return 1;

	ComponentList components;
	AddEngineComponents(components);

	Editor editor(engine, consolePanel, components);
	while (engine.BeginFrame())
	{
		editor.Update(engine.GetDeltaTime());
		engine.EndFrame();
	}
	return 0;
}
