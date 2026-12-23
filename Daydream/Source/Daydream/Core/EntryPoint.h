//#define _CRTDBG_MAP_ALLOC
//#include <stdlib.h>
//#include <crtdbg.h>

namespace Daydream
{
	extern Application* CreateApplication();
}

int main(int argc, char** argv)
{
	//_CrtSetBreakAlloc(113744);
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
	Daydream::Logger::Init();

	Daydream::EngineOptions options;
	if (!Daydream::ParseArguments(argc, argv, options))
	{
		return 2;
	}
	if (options.isHelpRequested)
	{
		Daydream::PrintUsage();
		return 0;
	}

	Daydream::Application* application = Daydream::CreateApplication();
	application->ApplyOptions(options);

	const bool isStarted = application->Init();
	if (isStarted)
	{
		application->Run();
	}

	// Init can stop halfway, so whatever was created must be cleaned up even when it fails.
	const bool isClosed = application->Exit();

	delete application;
	application = nullptr;

	Daydream::Logger::Shutdown();

	return isStarted && isClosed ? 0 : 1;
}
