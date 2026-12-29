#include "Editor.h"

#include "ReverieGUI/ReverieGUI.h"

#include "Base/Data/DataFile.h"
#include "Base/IO/FileSystem.h"
#include "Daydream/Scene/SceneFile.h"
#include "Daydream/Scene/Components/LightComponents.h"
#include "Daydream/Scene/Components/SkyComponent.h"

namespace Daydream
{
	namespace
	{
		const Path SceneFolder = "Asset/Scene";
		const FileFilter SceneFilter = { "Scene", { ".ddscene" } };
		constexpr Float32 SaveInterval = 1.0f;   // 초. 에디터가 갑자기 꺼져도 배치가 남도록 끌 때만이 아니라 중간에도 저장한다
	}

	Editor::Editor(Engine& _engine, ConsolePanel& _consolePanel, const ComponentList& _components, const EditorSettings& _settings, bool _keepsSettings)
		: window(_engine.GetWindow()), renderer(_engine.GetRenderer()), assetManager(_engine.GetAssetManager()), input(_engine.GetWindow()), gui(_engine.GetGuiContext()), requestExit([&_engine]() { _engine.RequestExit(); }), keepsSettings(_keepsSettings), savedSettings(_settings), workspace(_components)
	{
		editorCamera = MakeUnique<EditorCamera>();
		editorCamera->SetPosition({ 0.0f,0.0f,-2.0f });

		sceneRenderer = MakeUnique<SceneRenderer>(_engine.GetRenderDevice(), renderer.GetFrameResources(), assetManager);

		viewportPanel = MakeUnique<ViewportPanel>(workspace, editorCamera.Get(), sceneRenderer.Get(), assetManager);
		propertyPanel = MakeUnique<PropertyPanel>(workspace, assetManager);
		sceneHierarchyPanel = MakeUnique<SceneHierarchyPanel>(workspace);
		assetBrowserPanel = MakeUnique<AssetBrowserPanel>(assetManager);
		assetBrowserPanel->SetSceneOpener([this](const Path& _path) { OpenSceneAfterSaving(_path); });
		fileDialog = MakeUnique<FileDialog>(dialogs);
		if (!_settings.lastFolder.IsEmpty()) fileDialog->SetLastFolder(_settings.lastFolder);
		renderGraphPanel = MakeUnique<RenderGraphPanel>(*sceneRenderer->GetRenderGraph());

		editorPanels.Add(&_consolePanel);
		editorPanels.Add(viewportPanel.Get());
		editorPanels.Add(propertyPanel.Get());
		editorPanels.Add(sceneHierarchyPanel.Get());
		editorPanels.Add(assetBrowserPanel.Get());
		editorPanels.Add(renderGraphPanel.Get());

		isTestOpen = _settings.isTestOpen;
		renderGraphPanel->SetOpen(_settings.isRenderGraphOpen);
		renderer.SetVSync(window, _settings.isVSync);
		if (!gui.LoadWindows(_settings.panelLayout)) SetDefaultDockLayout(gui);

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

		UpdateScene(_deltaTime);
		DrawGui();

		timeUntilSave -= _deltaTime;
		if (timeUntilSave <= 0.0f && gui.GetActiveId() == Reverie::InvalidWidgetId)   // 창을 끄는 중이면 놓을 때까지 기다린다
		{
			SaveSettingsIfChanged();
			timeUntilSave = SaveInterval;
		}
	}

	EditorSettings Editor::GetSettings() const
	{
		return
		{
			.window = window.GetPlacement(),
			.panelLayout = gui.SaveWindows(),
			.isVSync = window.IsVSync(),
			.isRenderGraphOpen = renderGraphPanel->IsOpen(),
			.isTestOpen = isTestOpen,
			.lastFolder = fileDialog->GetLastFolder(),
		};
	}

	void Editor::SaveSettingsIfChanged()
	{
		if (!keepsSettings) return;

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
			.action = [this](const Path& _path) { SaveSceneTo(_path); } });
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
		const Entity light = CreateEntity(scene, "Directional Light");
		scene.store.Set(light, DirectionalLightComponent{});
		scene.store.Set(light, TransformComponent{ Transform(Vector3(), Vector3(50.0f, 30.0f, 0.0f)) });
		scene.store.Set(CreateEntity(scene, "Sky"), CreateDefaultSky());
		SetScene(Move(scene), path);
	}

	void Editor::SetScene(Scene _scene, const Path& _path)
	{
		workspace.SetScene(Move(_scene));
		scenePath = _path;
		savedScene = WriteScene(workspace.GetScene(), workspace.GetComponents());
	}

	bool Editor::SaveScene()
	{
		return SaveSceneTo(scenePath);
	}

	bool Editor::SaveSceneTo(const Path& _path)
	{
		const String nameBefore = workspace.GetScene().name;
		if (_path != scenePath) workspace.SetSceneName(_path.GetFileNameWithoutExt());

		DataValue data = WriteScene(workspace.GetScene(), workspace.GetComponents());
		String error;
		const Path folder = _path.GetParentPath();
		if (!folder.IsEmpty() && !FileSystem::MakeDirectory(folder))
		{
			workspace.SetSceneName(nameBefore);
			dialogs.ShowError("Could not save the scene", "The folder " + folder.ToString() + " can't be created.");
			return false;
		}
		if (!WriteDataFile(_path, data, error))
		{
			workspace.SetSceneName(nameBefore);
			dialogs.ShowError("Could not save the scene", error);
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
			{ "Save", Reverie::ModalKey::Enter, [this, _action]() { if (SaveScene()) nextAction = _action; } },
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

		workspace.UpdateWorldTransforms();

		SceneData sceneData;
		sceneData.cameraData = editorCamera->GetCameraData();
		sceneData.scene = &workspace.GetScene();
		sceneData.width = static_cast<UInt32>(viewportPanel->GetSize().x);
		sceneData.height = static_cast<UInt32>(viewportPanel->GetSize().y);
		sceneRenderer->RenderScene(renderer.GetRecorder(), sceneData);
	}

	void Editor::DrawGui()
	{
		HandleShortcuts(gui);

		gui.BeginLayout("Main", gui.GetDisplayRect(), { .direction = Reverie::Direction::Column, .style = { .background = gui.GetTheme().background } });
		DrawMenuBar(gui);
		Reverie::DockSpace(gui);
		gui.EndLayout();

		for (UIPanel* panel : editorPanels)
		{
			panel->OnGuiRender(gui);
		}
		if (isTestOpen) DrawTestWindow(gui);
		fileDialog->Draw(gui);
		dialogs.Draw(gui);
		workspace.SetEditSource(GetEditingWidget(gui));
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
		// 아직 만들지 않은 기능은 누를 수 없게 둔다
		const Reverie::MenuBarScope bar(_gui);
		if (const Reverie::MenuScope menu(_gui, "File"); menu)
		{
			if (Reverie::MenuItem(_gui, "New Scene", { .shortcut = "Ctrl+N" })) DoAfterSaving([this]() { NewScene(); });
			if (Reverie::MenuItem(_gui, "Open Scene...", { .shortcut = "Ctrl+O" })) ChooseSceneToOpen();
			if (Reverie::MenuItem(_gui, "Save Scene", { .shortcut = "Ctrl+S" })) SaveScene();
			if (Reverie::MenuItem(_gui, "Save Scene As...", { .shortcut = "Ctrl+Shift+S" })) ChooseWhereToSaveScene();
			Reverie::Separator(_gui);
			if (Reverie::MenuItem(_gui, "Exit")) Exit();
		}
		if (const Reverie::MenuScope menu(_gui, "Edit"); menu)
		{
			// "Undo Change Parent###Undo". 글자가 바뀌어도 같은 메뉴다
			const auto getLabel = [](const char* _action, StringView _edit) { return std::string(_action) + (_edit.IsEmpty() ? "" : " ") + String(_edit).CStr() + "###" + _action; };
			if (Reverie::MenuItem(_gui, getLabel("Undo", workspace.GetUndoName()), { .shortcut = "Ctrl+Z", .enabled = workspace.CanUndo() })) workspace.Undo();
			if (Reverie::MenuItem(_gui, getLabel("Redo", workspace.GetRedoName()), { .shortcut = "Ctrl+Y", .enabled = workspace.CanRedo() })) workspace.Redo();
		}
		if (const Reverie::MenuScope menu(_gui, "View"); menu)
		{
			if (Reverie::MenuItem(_gui, "Render Graph", { .checked = renderGraphPanel->IsOpen() })) renderGraphPanel->SetOpen(!renderGraphPanel->IsOpen());
			if (Reverie::MenuItem(_gui, "Test", { .checked = isTestOpen })) isTestOpen = !isTestOpen;
			Reverie::Separator(_gui);
			if (Reverie::MenuItem(_gui, "VSync", { .checked = window.IsVSync() })) renderer.SetVSync(window, !window.IsVSync());
			Reverie::Separator(_gui);
			if (Reverie::MenuItem(_gui, "Reset Layout")) SetDefaultDockLayout(_gui);
		}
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
		Reverie::Image(_gui, assetManager.GetAssetByPath<Texture2D>("Resource/skybox.hdr")->GetDefaultSRV()->GetGuiTextureId(), width, height);
		Reverie::Image(_gui, sceneRenderer->GetShadowMapView()->GetGuiTextureId(), width, height);
	}

	void Editor::HandleShortcuts(Reverie::Context& _gui)
	{
		if (_gui.TakeShortcut("Ctrl+S")) SaveScene();
		if (_gui.TakeShortcut("Ctrl+Shift+S")) ChooseWhereToSaveScene();
		if (_gui.TakeShortcut("Ctrl+N")) DoAfterSaving([this]() { NewScene(); });
		if (_gui.TakeShortcut("Ctrl+O")) ChooseSceneToOpen();
		if (_gui.GetActiveId() == Reverie::InvalidWidgetId)   // 끄는 중에 되돌리면 놓을 때까지의 변경이 섞인다
		{
			if (_gui.TakeShortcut("Ctrl+Z", true)) workspace.Undo();
			if (_gui.TakeShortcut("Ctrl+Y", true) || _gui.TakeShortcut("Ctrl+Shift+Z", true)) workspace.Redo();
		}

		// 카메라를 움직이는 동안 W와 E는 카메라의 키다
		if (viewportPanel->IsControllingCamera()) return;

		constexpr Reverie::Shortcut ViewKeys[] = { "1", "2", "3", "4", "5" };
		for (UInt32 i = 0; i < std::size(ViewKeys); ++i)
		{
			if (_gui.TakeShortcut(ViewKeys[i])) viewIndex = i;
		}

		if (_gui.TakeShortcut("Q")) viewportPanel->SetGizmoMode(GizmoMode::None);
		if (_gui.TakeShortcut("W")) viewportPanel->SetGizmoMode(GizmoMode::Translate);
		if (_gui.TakeShortcut("E")) viewportPanel->SetGizmoMode(GizmoMode::Rotate);
		if (_gui.TakeShortcut("R")) viewportPanel->SetGizmoMode(GizmoMode::Scale);
	}
}
