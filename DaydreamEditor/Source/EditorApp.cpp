#include <Daydream.h>

#include "Editor.h"
#include "EditorSettings.h"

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

	// 정한 만큼만 그리고 끝나는 자동 실행은 언제나 같은 화면이어야 하므로 설정을 읽지도 쓰지도 않는다
	const bool keepsSettings = options.frameCount == 0;
	const EditorSettings settings = keepsSettings ? LoadEditorSettings() : EditorSettings();
	if (!options.isSizeSpecified) options.windowPlacement = settings.window;

	ConsolePanel consolePanel; // 엔진이 시작하면서 남기는 로그도 받을 수 있게 먼저 만든다

	Engine engine;
	if (!engine.Start(options)) return 1;

	ComponentList components;
	AddEngineComponents(components);

	Editor editor(engine, consolePanel, components, settings, keepsSettings);
	// 기본 씬을 열 수 없으면 새 씬으로 시작한다. 명령줄에서 고른 씬이면 엉뚱한 화면으로 계속하지 않고 끝낸다
	String error;
	if (!editor.OpenScene(options.scenePath.IsEmpty() ? Path("Asset/Scene/Main.ddscene") : Path(options.scenePath), error))
	{
		DAYDREAM_ERROR("Could not open the scene. {0}", error);
		if (!options.scenePath.IsEmpty()) return 1;
	}
	engine.SetCloseHandler([&editor]() { editor.Exit(); });

	while (engine.BeginFrame())
	{
		editor.Update(engine.GetDeltaTime());
		engine.EndFrame();
	}
	return 0;
}
