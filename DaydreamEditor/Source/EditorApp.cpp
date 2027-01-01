#include <Daydream.h>

#include "Base/IO/FileSystem.h"
#include "Daydream/Core/CrashHandler.h"
#include "Daydream/Core/ErrorBox.h"

#include "CommandScript.h"
#include "Editor.h"
#include "EditorSettings.h"
#include "EditorTheme.h"
#include "ProjectBrowser.h"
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

		constexpr UInt32 BrowserWidth = 960;    // 프로젝트 탐색 창. 픽셀
		constexpr UInt32 BrowserHeight = 600;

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

		// 에셋과 씬, 설정은 "Asset/Scene/Main.ddscene"처럼 프로젝트 폴더에서 시작하는 경로로 다룬다. 그래서 작업 폴더를 그곳으로 옮긴다
		bool EnterProject(const String& _path, Project& _project, String& _error)
		{
			if (!OpenProject(_path.IsEmpty() ? Path(".") : Path(_path), _project, _error))
			{
				if (_path.IsEmpty()) _error += ". Choose a project with --project";
				return false;
			}
			if (!FileSystem::SetWorkingDirectory(_project.folder))
			{
				_error = _project.folder.ToString() + ": cannot use the folder";
				return false;
			}
			if (!FileSystem::MakeDirectory(_project.GetAssetFolder()))
			{
				_error = _project.GetAssetFolder().ToString() + ": cannot create the folder";
				return false;
			}
			return true;
		}

		// 탐색 창을 보여 주고 프로젝트를 고를 때까지 기다린다. 고르지 않고 창을 닫았으면 false
		bool ChooseProject(Engine& _engine, Project& _project)
		{
			ProjectBrowser browser(_engine.GetWindow(), _engine.GetGuiContext(), [&_project](const Path& _path, String& _error) { return EnterProject(_path.ToString(), _project, _error); });
			while (_engine.BeginFrame())
			{
				browser.Update();
				_engine.EndFrame();
				if (browser.IsDone()) return true;
			}
			return false;
		}

		EditorTheme LoadThemeOrWarn()
		{
			EditorTheme theme;
			String error;
			const Path file = GetEditorThemePath();
			if (!file.IsEmpty() && !LoadEditorTheme(file, theme, error)) DAYDREAM_WARN("The editor starts with the default theme. {0}", error);
			return theme;
		}

		// 지난번에 에디터가 있던 자리. 처음 여는 프로젝트면 탐색 창이 있던 곳에서 넓힌다
		WindowPlacement GetEditorPlacement(const DaydreamWindow& _window, const EngineOptions& _options, const EditorSettings& _settings)
		{
			if (_settings.window && !_options.isSizeSpecified) return *_settings.window;

			WindowPlacement placement = _window.GetPlacement();
			placement.x -= (static_cast<Int32>(_options.width) - static_cast<Int32>(placement.width)) / 2;
			placement.y -= (static_cast<Int32>(_options.height) - static_cast<Int32>(placement.height)) / 2;
			placement.width = _options.width;
			placement.height = _options.height;
			return placement;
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

			// 저절로 끝나는 자동 실행은 언제나 같은 화면이어야 하므로 설정을 읽지도 쓰지도 않는다. 물어볼 사람도 없다
			const bool keepsSettings = !_options.IsAutomatic();
			const bool asksForProject = keepsSettings && _options.projectPath.IsEmpty();
			Project project;
			EditorSettings settings;
			EngineOptions startOptions = _options;
			if (asksForProject)
			{
				startOptions.width = BrowserWidth;
				startOptions.height = BrowserHeight;
			}
			else
			{
				// 명령줄의 다른 상대 경로를 모두 읽은 뒤에 연다. --scene은 프로젝트 폴더에서 시작한다
				if (!EnterProject(_options.projectPath, project, _report.reason))
				{
					DAYDREAM_ERROR("Could not open the project. {0}", _report.reason);
					return StartFailed;
				}
				if (keepsSettings) settings = LoadEditorSettings();
				if (!_options.isSizeSpecified) startOptions.windowPlacement = settings.window;
				startOptions.windowTitle = project.name + " - " + _options.windowTitle;
			}

			ConsolePanel consolePanel; // 엔진이 시작하면서 남기는 로그도 받을 수 있게 먼저 만든다

			_report.api = GetAPIName(_options.rendererAPI);
			Engine engine;
			if (!engine.Start(startOptions))
			{
				_report.reason = "the engine could not start";
				return StartFailed;
			}

			EditorTheme theme;
			if (keepsSettings) theme = LoadThemeOrWarn();
			engine.GetGuiContext().GetTheme() = theme.GetUsed();   // 프로젝트 탐색 창에도 쓴다

			if (asksForProject)
			{
				if (!ChooseProject(engine, project))
				{
					if (!engine.IsDeviceLost()) return 0;
					_report.reason = "the GPU stopped working";
					return GPUStopped;
				}
				settings = LoadEditorSettings();
				engine.GetWindow().SetTitle(project.name + " - " + _options.windowTitle);
				engine.GetWindow().SetPlacement(GetEditorPlacement(engine.GetWindow(), _options, settings));
			}
			if (keepsSettings) RememberProject(project.folder);
			engine.LoadProjectAssets();

			ComponentList components;
			AddEngineComponents(components);
			UpdateList updates;
			AddEngineUpdates(updates);

			Editor editor(engine, consolePanel, components, updates, settings, theme, keepsSettings);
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
