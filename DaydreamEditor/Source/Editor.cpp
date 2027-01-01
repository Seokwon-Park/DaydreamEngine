#include "Editor.h"

#include "InputText.h"

#include "ReverieGUI/ReverieGUI.h"

#include "Base/Data/DataFile.h"
#include "Base/IO/FileSystem.h"
#include "Daydream/Scene/SceneFile.h"

namespace Daydream
{
	namespace
	{
		const Path SceneFolder = "Asset/Scene";
		const FileFilter SceneFilter = { "Scene", { ".ddscene" } };
		constexpr Float32 SaveInterval = 1.0f;   // 초. 에디터가 갑자기 꺼져도 배치가 남도록 끌 때만이 아니라 중간에도 저장한다
	}

	Editor::Editor(Engine& _engine, ConsolePanel& _consolePanel, const ComponentList& _components, const UpdateList& _updates, const EditorSettings& _settings, const EditorTheme& _theme, bool _keepsSettings)
		: window(_engine.GetWindow()), renderer(_engine.GetRenderer()), assetManager(_engine.GetAssetManager()), input(_engine.GetWindow()), gui(_engine.GetGuiContext()), consolePanel(_consolePanel), requestExit([&_engine]() { _engine.RequestExit(); }), keepsSettings(_keepsSettings), savedSettings(_settings), theme(_theme), savedTheme(_theme), startCamera(_settings.camera), workspace(_components, _updates)
	{
		editorCamera = MakeUnique<EditorCamera>();
		editorCamera->LookAt({ 3.0f, 2.5f, -5.0f }, {});
		editorCamera->SetSpeed(_settings.cameraSpeed);

		sceneRenderer = MakeUnique<SceneRenderer>(_engine.GetRenderDevice(), renderer.GetFrameResources(), assetManager);

		viewportPanel = MakeUnique<ViewportPanel>(workspace, editorCamera.Get(), sceneRenderer.Get(), assetManager, [this] { sceneHierarchyPanel->ShowSelection(); });
		propertyPanel = MakeUnique<PropertyPanel>(workspace, assetManager);
		sceneHierarchyPanel = MakeUnique<SceneHierarchyPanel>(workspace, commandMenu);
		assetBrowserPanel = MakeUnique<AssetBrowserPanel>(assetManager);
		assetBrowserPanel->SetSceneOpener([this](const Path& _path) { OpenSceneAfterSaving(_path); });
		if (!_settings.assetFolder.IsEmpty()) assetBrowserPanel->SetCurrentFolder(_settings.assetFolder);
		consolePanel.SetMinimumLevel(_settings.consoleLevel);
		fileDialog = MakeUnique<FileDialog>(dialogs);
		if (!_settings.lastFolder.IsEmpty()) fileDialog->SetLastFolder(_settings.lastFolder);
		fileDialog->SetOrder(_settings.fileOrder, _settings.isFileOrderDescending);
		renderGraphPanel = MakeUnique<RenderGraphPanel>(*sceneRenderer->GetRenderGraph(), *sceneRenderer->GetRenderGraphPreview());

		editorPanels.Add(&_consolePanel);
		editorPanels.Add(viewportPanel.Get());
		editorPanels.Add(propertyPanel.Get());
		editorPanels.Add(sceneHierarchyPanel.Get());
		editorPanels.Add(assetBrowserPanel.Get());
		editorPanels.Add(renderGraphPanel.Get());

		AddCommands();

		isTestOpen = _settings.isTestOpen;
		isGridVisible = _settings.isGridVisible;
		isAxisVisible = _settings.isAxisVisible;
		toolbar.SetHiddenGroups(_settings.hiddenToolbars);
		renderGraphPanel->SetOpen(_settings.isRenderGraphOpen);
		renderer.SetVSync(window, _settings.isVSync);
		if (!gui.LoadWindows(ToStdView(_settings.panelLayout))) SetDefaultDockLayout(gui);

		NewScene();
	}

	Editor::~Editor()
	{
		SaveSettingsIfChanged();
	}

	void Editor::Update(Float32 _deltaTime)
	{
		if (nextAction)
		{
			const Function<void()> action = Move(nextAction);
			nextAction = nullptr;
			action();
		}

		RunReceivedCommands();
		UpdateScene(_deltaTime);
		DrawGui();
		frameCount++;

		timeUntilSave -= _deltaTime;
		// 창이나 카메라를 움직이는 중이면 놓을 때까지 기다린다
		if (timeUntilSave <= 0.0f && gui.GetActiveId() == Reverie::InvalidWidgetId && !viewportPanel->IsControllingCamera())
		{
			SaveSettingsIfChanged();
			timeUntilSave = SaveInterval;
		}
	}

	bool Editor::Listen(const String& _name, String& _error)
	{
		listenName = _name;
		return commandServer.Open(_name, _error);
	}

	void Editor::RunReceivedCommands()
	{
		CommandServer::PersonState person;
		person.isHolding = gui.GetActiveId() != Reverie::InvalidWidgetId || viewportPanel->IsControllingCamera();
		person.question = dialogs.GetTitle();
		if (person.question.IsEmpty()) person.question = fileDialog->GetTitle();
		commandServer.Update(frameCount, person);
	}

	EditorSettings Editor::GetSettings() const
	{
		return
		{
			.window = window.GetPlacement(),
			.panelLayout = ToString(gui.SaveWindows()),
			.isVSync = window.IsVSync(),
			.isRenderGraphOpen = renderGraphPanel->IsOpen(),
			.isTestOpen = isTestOpen,
			.isGridVisible = isGridVisible,
			.isAxisVisible = isAxisVisible,
			.hiddenToolbars = toolbar.GetHiddenGroups(),
			.lastFolder = fileDialog->GetLastFolder(),
			.fileOrder = fileDialog->GetOrder(),
			.isFileOrderDescending = fileDialog->IsOrderDescending(),
			.assetFolder = assetBrowserPanel->GetCurrentFolder(),
			.consoleLevel = consolePanel.GetMinimumLevel(),
			.camera = SavedCamera{ scenePath, editorCamera->GetPosition(), editorCamera->GetRotation() },
			.cameraSpeed = editorCamera->GetSpeed(),
		};
	}

	void Editor::SaveSettingsIfChanged()
	{
		if (!keepsSettings) return;

		if (!(theme == savedTheme))
		{
			String error;
			const Path file = GetEditorThemePath();
			if (!file.IsEmpty() && !SaveEditorTheme(file, theme, error)) DAYDREAM_WARN("Could not save the theme of the editor. {0}", error);
			savedTheme = theme;   // 아래와 같다
		}

		EditorSettings settings = GetSettings();
		if (settings == savedSettings) return;
		SaveEditorSettings(settings);
		savedSettings = Move(settings);   // 저장하지 못했어도 다시 바뀔 때까지 되풀이하지 않는다
	}

	bool Editor::OpenScene(const Path& _path, String& _error)
	{
		DataValue data;
		if (!ReadDataFile(_path, data, _error)) return false;
		Scene scene;
		if (!ReadScene(data, workspace.GetComponents(), scene, _error))
		{
			_error = _path.ToString() + ": " + _error;
			return false;
		}
		SetScene(Move(scene), _path);
		if (startCamera && startCamera->scene == _path)
		{
			editorCamera->SetPosition(startCamera->position);
			editorCamera->SetRotation(startCamera->rotation);
		}
		startCamera = {};
		DAYDREAM_INFO("Opened {0}", _path.ToString());
		return true;
	}

	void Editor::OpenSceneAfterSaving(const Path& _path)
	{
		DoAfterSaving([this, _path]()
			{
				String error;
				if (!OpenScene(_path, error)) dialogs.ShowError("Could not open the scene", error);
			});
	}

	void Editor::ChooseSceneToOpen()
	{
		fileDialog->Show({ .kind = FileDialogKind::Open, .title = "Open Scene", .filters = { SceneFilter, { "All Files", {} } },
			.action = [this](const Path& _path) { OpenSceneAfterSaving(_path); } });
	}

	void Editor::ChooseWhereToSaveScene()
	{
		fileDialog->Show({ .kind = FileDialogKind::Save, .title = "Save Scene As", .folder = scenePath.GetParentPath(), .fileName = scenePath.GetFileName(), .filters = { SceneFilter },
			.action = [this](const Path& _path)
			{
				String error;
				if (!SaveScene(_path, error)) ShowSaveError(error);
			} });
	}

	void Editor::NewScene()
	{
		Path path = SceneFolder / "New Scene.ddscene";
		for (UInt32 i = 2; FileSystem::IsExist(path); i++)
		{
			path = SceneFolder / ("New Scene " + ToString(i) + ".ddscene");
		}

		Scene scene;
		scene.name = path.GetFileNameWithoutExt();
		SetScene(Move(scene), path);
	}

	void Editor::SetScene(Scene _scene, const Path& _path)
	{
		workspace.SetScene(Move(_scene));
		scenePath = _path;
		savedScene = WriteScene(workspace.GetScene(), workspace.GetComponents());
	}

	void Editor::ShowSaveError(const String& _error)
	{
		dialogs.ShowError("Could not save the scene", _error);
	}

	bool Editor::SaveScene(const Path& _path, String& _error)
	{
		const String nameBefore = workspace.GetScene().name;
		if (_path != scenePath) workspace.SetSceneName(_path.GetFileNameWithoutExt());

		DataValue data = WriteScene(workspace.GetScene(), workspace.GetComponents());
		const Path folder = _path.GetParentPath();
		if (!folder.IsEmpty() && !FileSystem::MakeDirectory(folder))
		{
			workspace.SetSceneName(nameBefore);
			_error = "The folder " + folder.ToString() + " can't be created.";
			return false;
		}
		if (!WriteDataFile(_path, data, _error))
		{
			workspace.SetSceneName(nameBefore);
			return false;
		}
		scenePath = _path;
		savedScene = Move(data);
		DAYDREAM_INFO("Saved {0}", scenePath.ToString());
		return true;
	}

	bool Editor::HasUnsavedChanges() const
	{
		return WriteScene(workspace.GetScene(), workspace.GetComponents()) != savedScene;
	}

	void Editor::DoAfterSaving(Function<void()> _action)
	{
		if (!HasUnsavedChanges())
		{
			nextAction = Move(_action);
			return;
		}
		dialogs.Show({ .title = "Unsaved Changes", .message = "Save the changes to " + String(scenePath.GetFileName()) + "?", .buttons =
		{
			{ "Save", Reverie::ModalKey::Enter, [this, _action]()
				{
					String error;
					if (SaveScene(scenePath, error)) nextAction = _action;
					else ShowSaveError(error);
				} },
			{ "Don't Save", Reverie::ModalKey::None, [this, _action]() { nextAction = _action; } },
			{ "Cancel", Reverie::ModalKey::Escape },
		} });
	}

	void Editor::Exit()
	{
		if (HasUnsavedChanges()) window.BringToFront();   // 최소화한 채로 닫으면 묻는 창이 보이지 않는다
		DoAfterSaving(requestExit);
	}

	void Editor::UpdateScene(Float32 _deltaTime)
	{
		if (const Vector2 size = viewportPanel->GetSize(); size.x >= 1.0f && size.y >= 1.0f)
		{
			editorCamera->UpdateAspectRatio(static_cast<UInt32>(size.x), static_cast<UInt32>(size.y));
		}
		editorCamera->Update(input);

		if (viewportPanel->IsControllingCamera())
		{
			editorCamera->ControlCameraView(input, _deltaTime);
		}
		editorCamera->UpdateOrbit(_deltaTime);

		if (PlaySession* play = workspace.GetPlay()) play->Update(_deltaTime);
		else workspace.UpdateWorldTransforms();

		SceneData sceneData;
		sceneData.cameraData = editorCamera->GetCameraData();
		sceneData.scene = &workspace.GetShownScene();
		sceneData.width = static_cast<UInt32>(viewportPanel->GetSize().x);
		sceneData.height = static_cast<UInt32>(viewportPanel->GetSize().y);
		sceneData.isGridVisible = isGridVisible;
		sceneData.isAxisVisible = isAxisVisible;
		sceneRenderer->RenderScene(renderer.GetRecorder(), sceneData);
	}

	void Editor::DrawGui()
	{
		gui.GetTheme() = theme.GetUsed();   // 그리는 동안에는 바꾸지 않는다. 스타일 창에서 고친 것은 다음 프레임부터 모든 창에 보인다
		if (!viewportPanel->IsControllingCamera()) commandMenu.HandleShortcuts(gui);   // 카메라를 움직이는 동안 W와 E 같은 글자는 카메라의 키다

		gui.BeginLayout("Main", gui.GetDisplayRect(), { .direction = Reverie::Direction::Column, .style = { .background = gui.GetTheme().background } });
		String status = !commandServer.IsOpen() ? "" : commandServer.GetConnectionCount() > 0 ? "Connected" : "Listening";
		if (workspace.IsPlaying()) status = status.IsEmpty() ? String("Playing") : "Playing, " + status;
		titleBar.Draw(gui, [this] { DrawMenuBar(gui); }, status);
		toolbar.Draw(gui, commandMenu);
		Reverie::DockSpace(gui);
		gui.EndLayout();

		for (UIPanel* panel : editorPanels)
		{
			panel->OnGuiRender(gui);
		}
		if (isTestOpen) DrawTestWindow(gui);
		if (isSettingsOpen) DrawSettingsWindow(gui);
		if (isStyleOpen) DrawStyleWindow(gui);
		if (isGuiDebugOpen) Reverie::DebugWindow(gui, { .open = &isGuiDebugOpen });
		fileDialog->Draw(gui);
		dialogs.Draw(gui);
		workspace.UpdateEditSource(GetEditingWidget(gui));
	}

	void Editor::SetDefaultDockLayout(Reverie::Context& _gui)
	{
		using Reverie::DockNode;
		_gui.SetDockLayout(DockNode::Row(
		{
			DockNode::Column(
			{
				DockNode::Row({ DockNode::Window("Scene Hierarchy"), DockNode::Window("Viewport", 3.0f) }, 2.5f),
				DockNode::Row({ DockNode::Window("Console"), DockNode::Window("Asset Browser") }),
			}, 3.0f),
			DockNode::Tabs({ "Properties", "Test" }),
		}));
	}

	void Editor::DrawMenuBar(Reverie::Context& _gui)
	{
		const Reverie::MenuBarScope bar(_gui);
		if (const Reverie::MenuScope menu(_gui, "File"); menu)
		{
			commandMenu.DrawItem(_gui, "NewSceneAfterSaving");
			commandMenu.DrawItem(_gui, "ChooseSceneToOpen");
			commandMenu.DrawItem(_gui, "SaveScene");
			commandMenu.DrawItem(_gui, "ChooseWhereToSaveScene");
			Reverie::Separator(_gui);
			commandMenu.DrawItem(_gui, "AllowConnections");
			Reverie::Separator(_gui);
			commandMenu.DrawItem(_gui, "ExitAfterSaving");
		}
		if (const Reverie::MenuScope menu(_gui, "Edit"); menu)
		{
			commandMenu.DrawItem(_gui, "Undo");
			commandMenu.DrawItem(_gui, "Redo");
			Reverie::Separator(_gui);
			commandMenu.DrawItem(_gui, "ShowSettings");
			commandMenu.DrawItem(_gui, "ShowStyle");
			commandMenu.DrawItem(_gui, "ToggleLightTheme");
		}
		if (const Reverie::MenuScope menu(_gui, "Play"); menu)
		{
			commandMenu.DrawItem(_gui, "Play");
			commandMenu.DrawItem(_gui, "Stop");
		}
		if (const Reverie::MenuScope menu(_gui, "View"); menu)
		{
			commandMenu.DrawItem(_gui, "ShowRenderGraph");
			commandMenu.DrawItem(_gui, "ShowTest");
			commandMenu.DrawItem(_gui, "ShowGuiDebug");
			if (const Reverie::MenuScope toolbars(_gui, "Toolbars"); toolbars) toolbar.DrawMenu(_gui, commandMenu);
			Reverie::Separator(_gui);
			commandMenu.DrawItem(_gui, "ShowGrid");
			commandMenu.DrawItem(_gui, "ShowAxes");
			commandMenu.DrawItem(_gui, "ToggleVSync");
			Reverie::Separator(_gui);
			commandMenu.DrawItem(_gui, "ResetLayout");
		}
	}

	void Editor::DrawSettingsWindow(Reverie::Context& _gui)
	{
		const Reverie::WindowScope window(_gui, "Settings", { .rect = { 440.0f, 200.0f, 400.0f, 200.0f }, .open = &isSettingsOpen });
		if (!window) return;

		if (const Reverie::SectionScope section(_gui, "Camera"); section)
		{
			CameraSpeed speed = editorCamera->GetSpeed();
			Reverie::Slider(_gui, "Rotation Speed", speed.rotation, { .min = CameraSpeed::MinRotation, .max = CameraSpeed::MaxRotation });
			Reverie::Tooltip(_gui, "How many degrees the camera turns when the mouse moves 1 pixel.");
			Reverie::DragFloat(_gui, "Move Speed", speed.movement, { .speed = 0.05f, .min = CameraSpeed::MinMovement, .max = CameraSpeed::MaxMovement });
			Reverie::Tooltip(_gui, "How many units the camera moves in 1 second.");
			if (Reverie::Button(_gui, "Reset")) speed = {};
			editorCamera->SetSpeed(speed);
		}
	}

	void Editor::DrawStyleWindow(Reverie::Context& _gui)
	{
		const Reverie::WindowScope window(_gui, "Style", { .rect = { 440.0f, 120.0f, 460.0f, 520.0f }, .minSize = { 340.0f, 200.0f }, .open = &isStyleOpen });
		if (!window) return;

		const Reverie::Theme defaultTheme = theme.GetDefault();
		{
			const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap });
			const Reverie::DisabledScope disabled(_gui, theme.GetUsed() == defaultTheme);
			if (Reverie::Button(_gui, "Reset All", Reverie::Size::Grow())) theme.GetUsed() = defaultTheme;
			Reverie::Tooltip(_gui, theme.isLight ? "Undo every change to the light theme. The dark theme stays as it is." : "Undo every change to the dark theme. The light theme stays as it is.");
			if (Reverie::Button(_gui, "Copy as C++", Reverie::Size::Grow())) _gui.SetClipboardText(Reverie::WriteThemeCode(theme.GetUsed(), defaultTheme));
			Reverie::Tooltip(_gui, "Copy the changed values as code for Reverie::Theme.");
		}
		(void)InputText(_gui, "##Search", styleFilter, { .hint = "Search" });

		const Reverie::ScrollScope list(_gui, "Fields", { .gap = 4.0f });
		Reverie::ThemeEdit(_gui, theme.GetUsed(), defaultTheme, { .filter = ToStdView(styleFilter) });
	}

	void Editor::DrawTestWindow(Reverie::Context& _gui)
	{
		// 프레임마다 흔들리지 않게 고른다
		smoothedFrameTime = smoothedFrameTime > 0.0f ? Math::Lerp(smoothedFrameTime, _gui.GetDeltaTime(), 0.02f) : _gui.GetDeltaTime();

		const Reverie::WindowScope window(_gui, "Test", { .rect = { 900.0f, 80.0f, 340.0f, 420.0f }, .open = &isTestOpen });
		if (!window) return;

		char text[32];
		snprintf(text, sizeof(text), "FPS: %.1f", smoothedFrameTime > 0.0f ? 1.0f / smoothedFrameTime : 0.0f);
		Reverie::Text(_gui, text);

		const Reverie::Size width = Reverie::Size::Fixed(viewportPanel->GetSize().x / _gui.GetScale() / 3.0f);
		const Reverie::Size height = Reverie::Size::Fixed(viewportPanel->GetSize().y / _gui.GetScale() / 3.0f);
		if (const Texture2D* sky = assetManager.GetAsset<Texture2D>(AssetDefaults::SkyPanoramaHandle))
		{
			Reverie::Image(_gui, sky->GetDefaultSRV()->GetGuiTextureId(), width, height);
		}
		Reverie::Image(_gui, sceneRenderer->GetShadowMapView()->GetGuiTextureId(), width, height);
	}
}
