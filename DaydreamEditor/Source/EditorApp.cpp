#include <Daydream.h>

#include "Base/IO/FileSystem.h"
#include "Daydream/Core/CrashHandler.h"
#include "Daydream/Core/ErrorBox.h"

#include "CommandScript.h"
#include "Editor.h"
#include "EditorSettings.h"
#include "RunReport.h"

namespace Daydream
{
	namespace
	{
		// PrintUsage에 적은 것과 같다
		constexpr int StartFailed = 1;
		constexpr int BadOption = 2;
		constexpr int ScriptFailed = 3;
		constexpr int GPUStopped = 5;   // 4는 ExitOnCrash가 쓴다

		bool ReadScript(const String& _path, CommandScript& _script, String& _error)
		{
			String text;
			if (!FileSystem::ReadWholeFile(_path, text))
			{
				_error = _path + ": cannot read the file";
				return false;
			}
			return _script.Read(_path, text, _error);
		}

		int Run(EngineOptions _options, RunReport& _report)
		{
			const bool hasScript = !_options.scriptPath.IsEmpty();
			CommandScript script;
			if (hasScript && !ReadScript(_options.scriptPath, script, _report.reason))
			{
				DAYDREAM_ERROR("{}", _report.reason);
				return ScriptFailed;
			}

			// 저절로 끝나는 자동 실행은 언제나 같은 화면이어야 하므로 설정을 읽지도 쓰지도 않는다
			const bool keepsSettings = !_options.IsAutomatic();
			const EditorSettings settings = keepsSettings ? LoadEditorSettings() : EditorSettings();
			if (!_options.isSizeSpecified) _options.windowPlacement = settings.window;

			ConsolePanel consolePanel; // 엔진이 시작하면서 남기는 로그도 받을 수 있게 먼저 만든다

			_report.api = GetAPIName(_options.rendererAPI);
			Engine engine;
			if (!engine.Start(_options))
			{
				_report.reason = "the engine could not start";
				return StartFailed;
			}

			ComponentList components;
			AddEngineComponents(components);

			Editor editor(engine, consolePanel, components, settings, keepsSettings);
			if (!editor.IsValid())
			{
				_report.reason = "the editor could not create what it draws the scene with";
				DAYDREAM_ERROR("{}", _report.reason);
				return StartFailed;
			}
			// 명령줄에서 고른 씬을 열 수 없으면 엉뚱한 화면으로 계속하지 않고 끝낸다
			String error;
			if (!_options.scenePath.IsEmpty() && !editor.OpenScene(_options.scenePath, error))
			{
				DAYDREAM_ERROR("Could not open the scene. {0}", error);
				_report.reason = error;
				return StartFailed;
			}
			if (!_options.listenName.IsEmpty() && !editor.Listen(_options.listenName, error))
			{
				editor.ShowError("Other programs can't connect", error);
				if (_options.IsAutomatic())
				{
					_report.reason = error;
					return StartFailed;
				}
			}
			// 스크립트가 바꾼 것은 저장할지 묻지 않는다. 저장하려면 스크립트에 SaveScene을 적는다
			if (!hasScript) engine.SetCloseHandler([&editor]() { editor.Exit(); });

			while (engine.BeginFrame())
			{
				if (hasScript)
				{
					script.Update(editor.GetCommands(), engine.GetFrameCount());
					if (script.IsDone()) engine.RequestExit();
				}
				editor.Update(engine.GetDeltaTime());
				engine.EndFrame();
			}

			_report.frameCount = engine.GetFrameCount();
			if (hasScript) _report.commands = script.GetResults();
			if (engine.IsDeviceLost())
			{
				_report.reason = "the GPU stopped working";
				return GPUStopped;
			}
			if (!hasScript) return 0;

			if (!script.IsDone()) _report.reason = script.GetPosition() + ": the editor was closed before the script ended";
			else _report.reason = script.GetError();
			if (_report.reason.IsEmpty()) return 0;

			DAYDREAM_ERROR("{}", _report.reason);
			return ScriptFailed;
		}
	}
}

int main(int argc, char** argv)
{
	using namespace Daydream;

	// 지우지 않은 메모리가 있으면 끝날 때 디버거의 출력 창에 알린다
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
	Logger::Init();

	EngineOptions options;
	options.windowTitle = "Daydream Engine Editor";
	options.hasCustomTitleBar = true;
	if (!ParseArguments(argc, argv, options)) return BadOption;
	if (options.isHelpRequested)
	{
		PrintUsage();
		return 0;
	}
	if (options.IsAutomatic()) ExitOnCrash();

	RunReport report;
	if (!options.reportPath.IsEmpty() && !report.Start(options.reportPath)) return BadOption;

	// 엔진과 에디터가 모두 지워진 뒤에 적는다. 끄다가 난 오류도 들어간다
	const int exitCode = Run(options, report);
	if (exitCode == StartFailed && !options.IsAutomatic()) ShowErrorBox("Daydream Engine could not start", report.GetErrors());
	if (exitCode == GPUStopped && !options.IsAutomatic()) ShowErrorBox("Daydream Engine had to close", report.GetErrors());
	if (!report.Finish(exitCode) && exitCode == 0) return StartFailed;
	return exitCode;
}
