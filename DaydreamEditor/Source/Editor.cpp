#include "Editor.h"

#include "Commands.h"
#include "SceneEdit.h"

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
		: window(_engine.GetWindow()), renderer(_engine.GetRenderer()), assetManager(_engine.GetAssetManager()), input(_engine.GetWindow()), gui(_engine.GetGuiContext()), consolePanel(_consolePanel), requestExit([&_engine]() { _engine.RequestExit(); }), keepsSettings(_keepsSettings), savedSettings(_settings), startCamera(_settings.camera), workspace(_components)
	{
		editorCamera = MakeUnique<EditorCamera>();
		editorCamera->SetPosition({ 0.0f,0.0f,-2.0f });

		sceneRenderer = MakeUnique<SceneRenderer>(_engine.GetRenderDevice(), renderer.GetFrameResources(), assetManager);

		viewportPanel = MakeUnique<ViewportPanel>(workspace, editorCamera.Get(), sceneRenderer.Get(), assetManager);
		propertyPanel = MakeUnique<PropertyPanel>(workspace, assetManager);
		sceneHierarchyPanel = MakeUnique<SceneHierarchyPanel>(workspace, commands);
		assetBrowserPanel = MakeUnique<AssetBrowserPanel>(assetManager);
		assetBrowserPanel->SetSceneOpener([this](const Path& _path) { OpenSceneAfterSaving(_path); });
		if (!_settings.assetFolder.IsEmpty()) assetBrowserPanel->SetCurrentFolder(_settings.assetFolder);
		consolePanel.SetMinimumLevel(_settings.consoleLevel);
		fileDialog = MakeUnique<FileDialog>(dialogs);
		if (!_settings.lastFolder.IsEmpty()) fileDialog->SetLastFolder(_settings.lastFolder);
		fileDialog->SetOrder(_settings.fileOrder, _settings.isFileOrderDescending);
		renderGraphPanel = MakeUnique<RenderGraphPanel>(*sceneRenderer->GetRenderGraph());

		editorPanels.Add(&_consolePanel);
		editorPanels.Add(viewportPanel.Get());
		editorPanels.Add(propertyPanel.Get());
		editorPanels.Add(sceneHierarchyPanel.Get());
		editorPanels.Add(assetBrowserPanel.Get());
		editorPanels.Add(renderGraphPanel.Get());

		AddCommands();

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
		// 창이나 카메라를 움직이는 중이면 놓을 때까지 기다린다
		if (timeUntilSave <= 0.0f && gui.GetActiveId() == Reverie::InvalidWidgetId && !viewportPanel->IsControllingCamera())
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
			.fileOrder = fileDialog->GetOrder(),
			.isFileOrderDescending = fileDialog->IsOrderDescending(),
			.assetFolder = assetBrowserPanel->GetCurrentFolder(),
			.consoleLevel = consolePanel.GetMinimumLevel(),
			.camera = SavedCamera{ scenePath, editorCamera->GetPosition(), editorCamera->GetRotation() },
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
		commands.HandleShortcuts(gui);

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

	void Editor::AddCommands()
	{
		commands.Add({ .name = "NewScene", .label = "New Scene", .description = "Start a scene with only a light and a sky.", .shortcuts = { "Ctrl+N" },
			.run = [this]() { DoAfterSaving([this]() { NewScene(); }); } });
		commands.Add({ .name = "OpenScene", .label = "Open Scene...", .description = "Choose a scene file and open it.", .shortcuts = { "Ctrl+O" },
			.run = [this]() { ChooseSceneToOpen(); } });
		commands.Add({ .name = "SaveScene", .label = "Save Scene", .description = "Save the scene to its file.", .shortcuts = { "Ctrl+S" },
			.run = [this]() { SaveScene(); } });
		commands.Add({ .name = "SaveSceneAs", .label = "Save Scene As...", .description = "Choose a file and save the scene to it.", .shortcuts = { "Ctrl+Shift+S" },
			.run = [this]() { ChooseWhereToSaveScene(); } });
		commands.Add({ .name = "Exit", .label = "Exit", .description = "Close the editor.",
			.run = [this]() { Exit(); } });

		commands.Add({ .name = "Undo", .label = "Undo", .description = "Undo the last edit of the scene.", .shortcuts = { "Ctrl+Z" }, .repeats = true,
			.run = [this]() { workspace.Undo(); },
			.isEnabled = [this]() { return workspace.CanUndo(); },
			.getDetail = [this]() { return String(workspace.GetUndoName()); } });
		commands.Add({ .name = "Redo", .label = "Redo", .description = "Do the last undone edit again.", .shortcuts = { "Ctrl+Y", "Ctrl+Shift+Z" }, .repeats = true,
			.run = [this]() { workspace.Redo(); },
			.isEnabled = [this]() { return workspace.CanRedo(); },
			.getDetail = [this]() { return String(workspace.GetRedoName()); } });

		// 씬을 고치는 명령이 실패하면 로그에 남긴다
		const auto edit = [this](bool (*_edit)(Workspace&, String&)) -> Function<void()>
			{
				return [this, _edit]()
					{
						String error;
						if (!_edit(workspace, error)) DAYDREAM_ERROR("Could not edit the scene: {}", error);
					};
			};
		const Function<bool()> hasSelection = [this]() { return !workspace.GetSelection().IsNull(); };
		commands.Add({ .name = "CreateEntity", .label = "Create Empty Entity", .description = "Create an entity at the top level and select it.",
			.run = edit([](Workspace& _workspace, String& _error) { return !CreateEntity(_workspace, "Empty Entity", {}, _error).IsNull(); }) });
		commands.Add({ .name = "CreateCamera", .label = "Create Camera", .description = "Create an entity with a Camera component at the top level and select it.",
			.run = edit([](Workspace& _workspace, String& _error)
				{
					SceneEdit edit(_workspace, "Create Camera");
					const EntityId camera = CreateEntity(_workspace, "Camera", {}, _error);
					if (camera.IsNull() || !AddComponent(_workspace, camera, "Camera", _error)) return false;
					edit.Finish();
					return true;
				}) });
		commands.Add({ .name = "CreateChildEntity", .label = "Create Child Entity", .description = "Create an entity as a child of the selected one and select it.",
			.run = edit([](Workspace& _workspace, String& _error) { return !CreateEntity(_workspace, "Child Entity", _workspace.GetSelection(), _error).IsNull(); }),
			.isEnabled = hasSelection });
		commands.Add({ .name = "DeleteEntity", .label = "Delete", .description = "Delete the selected entity and its children.", .shortcuts = { "Del" },
			.run = edit([](Workspace& _workspace, String& _error) { return DeleteEntity(_workspace, _workspace.GetSelection(), _error); }),
			.isEnabled = hasSelection });

		// 카메라를 움직이는 동안 W와 E는 카메라의 키다
		const Function<bool()> canUseGizmo = [this]() { return !viewportPanel->IsControllingCamera(); };
		commands.Add({ .name = "HideGizmo", .label = "Hide Gizmo", .description = "Show no gizmo on the selected entity.", .shortcuts = { "Q" },
			.run = [this]() { viewportPanel->SetGizmoMode(GizmoMode::None); }, .isEnabled = canUseGizmo });
		commands.Add({ .name = "MoveGizmo", .label = "Move Gizmo", .description = "Move the selected entity in the viewport.", .shortcuts = { "W" },
			.run = [this]() { viewportPanel->SetGizmoMode(GizmoMode::Translate); }, .isEnabled = canUseGizmo });
		commands.Add({ .name = "RotateGizmo", .label = "Rotate Gizmo", .description = "Rotate the selected entity in the viewport.", .shortcuts = { "E" },
			.run = [this]() { viewportPanel->SetGizmoMode(GizmoMode::Rotate); }, .isEnabled = canUseGizmo });
		commands.Add({ .name = "ScaleGizmo", .label = "Scale Gizmo", .description = "Scale the selected entity in the viewport.", .shortcuts = { "R" },
			.run = [this]() { viewportPanel->SetGizmoMode(GizmoMode::Scale); }, .isEnabled = canUseGizmo });

		commands.Add({ .name = "ShowRenderGraph", .label = "Render Graph", .description = "Show or hide the Render Graph window.",
			.run = [this]() { renderGraphPanel->SetOpen(!renderGraphPanel->IsOpen()); },
			.isChecked = [this]() { return renderGraphPanel->IsOpen(); } });
		commands.Add({ .name = "ShowTest", .label = "Test", .description = "Show or hide the Test window with the frame rate and the shadow map.",
			.run = [this]() { isTestOpen = !isTestOpen; },
			.isChecked = [this]() { return isTestOpen; } });
		commands.Add({ .name = "VSync", .label = "VSync", .description = "Turn vertical sync on or off.",
			.run = [this]() { renderer.SetVSync(window, !window.IsVSync()); },
			.isChecked = [this]() { return window.IsVSync(); } });
		commands.Add({ .name = "ResetLayout", .label = "Reset Layout", .description = "Put the windows back in their default places.",
			.run = [this]() { SetDefaultDockLayout(gui); } });
	}

	void Editor::DrawMenuBar(Reverie::Context& _gui)
	{
		const Reverie::MenuBarScope bar(_gui);
		if (const Reverie::MenuScope menu(_gui, "File"); menu)
		{
			commands.DrawMenuItem(_gui, "NewScene");
			commands.DrawMenuItem(_gui, "OpenScene");
			commands.DrawMenuItem(_gui, "SaveScene");
			commands.DrawMenuItem(_gui, "SaveSceneAs");
			Reverie::Separator(_gui);
			commands.DrawMenuItem(_gui, "Exit");
		}
		if (const Reverie::MenuScope menu(_gui, "Edit"); menu)
		{
			commands.DrawMenuItem(_gui, "Undo");
			commands.DrawMenuItem(_gui, "Redo");
		}
		if (const Reverie::MenuScope menu(_gui, "View"); menu)
		{
			commands.DrawMenuItem(_gui, "ShowRenderGraph");
			commands.DrawMenuItem(_gui, "ShowTest");
			Reverie::Separator(_gui);
			commands.DrawMenuItem(_gui, "VSync");
			Reverie::Separator(_gui);
			commands.DrawMenuItem(_gui, "ResetLayout");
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
}
