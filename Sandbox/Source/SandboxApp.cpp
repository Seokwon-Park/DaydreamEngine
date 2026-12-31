#include <Daydream.h>

#include "Daydream/Core/CrashHandler.h"

#include "Sandbox2D.h"

int main(int argc, char** argv)
{
	using namespace Daydream;

	// 지우지 않은 메모리가 있으면 끝날 때 디버거의 출력 창에 알린다
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
	Logger::Init();

	EngineOptions options;
	options.windowTitle = "Sandbox";
	options.rendererAPI = RendererAPIType::DirectX12;
	if (!ParseArguments(argc, argv, options)) return 2;
	if (options.isHelpRequested)
	{
		PrintUsage();
		return 0;
	}
	if (options.IsAutomatic()) ExitOnCrash();

	Engine engine;
	if (!engine.Start(options)) return 1;
	engine.LoadProjectAssets();

	Sandbox2D sandbox;
	while (engine.BeginFrame())
	{
		sandbox.Update(engine.GetDeltaTime());
		engine.EndFrame();
	}
	return 0;
}
