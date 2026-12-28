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
		constexpr Float32 SaveInterval = 1.0f;   // 초. 에디터가 갑자기 꺼져도 배치가 남도록 끌 때만이 아니라 중간에도 저장한다
	}

	Editor::Editor(Engine& _engine, ConsolePanel& _consolePanel, const ComponentList& _components, const EditorSettings& _settings, bool _keepsSettings)
		: window(_engine.GetWindow()), renderer(_engine.GetRenderer()), assetManager(_engine.GetAssetManager()), input(_engine.GetWindow()), gui(_engine.GetGuiContext()), requestExit([&_engine]() { _engine.RequestExit(); }), keepsSettings(_keepsSettings), savedSettings(_settings), components(_components)
	{
		editorCamera = MakeUnique<EditorCamera>();
		editorCamera->SetPosition({ 0.0f,0.0f,-2.0f });

		activeScene = MakeUnique<Scene>();

		sceneRenderer = MakeUnique<SceneRenderer>(_engine.GetRenderDevice(), renderer.GetFrameResources(), assetManager);

		viewportPanel = MakeUnique<ViewportPanel>(activeScene.Get(), editorCamera.Get(), sceneRenderer.Get(), assetManager);
		propertyPanel = MakeUnique<PropertyPanel>(activeScene.Get(), _components, assetManager);
		sceneHierarchyPanel = MakeUnique<SceneHierarchyPanel>();
		assetBrowserPanel = MakeUnique<AssetBrowserPanel>(assetManager);
		assetBrowserPanel->SetSceneOpener([this](const Path& _path) { DoAfterSaving([this, _path]() { OpenScene(_path); }); });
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

	bool Editor::OpenScene(const Path& _path)
	{
		DataValue data;
		String error;
		if (!ReadDataFile(_path, data, error))
		{
			DAYDREAM_ERROR("Could not open the scene. {0}", error);
			return false;
		}
		Scene scene;
		if (!ReadScene(data, components, scene, error))
		{
			DAYDREAM_ERROR("Could not open the scene {0}. {1}", _path.ToString(), error);
			return false;
		}
		SetScene(Move(scene), _path);
		DAYDREAM_INFO("Opened {0}", _path.ToString());
		return true;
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
		*activeScene = Move(_scene);   // 패널은 같은 Scene을 계속 가리킨다
		scenePath = _path;
		savedScene = WriteScene(*activeScene, components);
		sceneHierarchyPanel->SetCurrentContext(activeScene.Get());
	}

	bool Editor::SaveScene()
	{
		DataValue data = WriteScene(*activeScene, components);
		String error;
		const Path folder = scenePath.GetParentPath();
		if (!folder.IsEmpty() && !FileSystem::MakeDirectory(folder))
		{
			DAYDREAM_ERROR("Could not save the scene. The folder {0} can't be created.", folder.ToString());
			return false;
		}
		if (!WriteDataFile(scenePath, data, error))
		{
			DAYDREAM_ERROR("Could not save the scene. {0}", error);
			return false;
		}
		savedScene = Move(data);
		DAYDREAM_INFO("Saved {0}", scenePath.ToString());
		return true;
	}

	bool Editor::HasUnsavedChanges() const
	{
		return WriteScene(*activeScene, components) != savedScene;
	}

	void Editor::DoAfterSaving(Function<void()> _action)
	{
		if (HasUnsavedChanges())
		{
			askedAction = Move(_action);
			shouldAsk = true;
		}
		else
		{
			nextAction = Move(_action);
		}
	}

	void Editor::UpdateScene(Float32 _deltaTime)
	{
		if (const Vector2 size = viewportPanel->GetSize(); size.x >= 1.0f && size.y >= 1.0f)
		{
			editorCamera->UpdateAspectRatio(static_cast<UInt32>(size.x), static_cast<UInt32>(size.y));
		}
		editorCamera->Update(input);
		sceneHierarchyPanel->Update();

		if (viewportPanel->IsControllingCamera())
		{
			editorCamera->ControlCameraView(input, _deltaTime);
		}

		UpdateWorldTransforms(*activeScene);

		SceneData sceneData;
		sceneData.cameraData = editorCamera->GetCameraData();
		sceneData.scene = activeScene.Get();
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

		const Entity selectedEntity = sceneHierarchyPanel->GetSelectedEntity();
		propertyPanel->SetSelectedEntity(selectedEntity);
		viewportPanel->SetSelectedEntity(selectedEntity);
		for (UIPanel* panel : editorPanels)
		{
			panel->OnGuiRender(gui);
		}
		if (isTestOpen) DrawTestWindow(gui);
		DrawSaveQuestion(gui);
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
			(void)Reverie::MenuItem(_gui, "Open Scene...", { .shortcut = "Ctrl+O", .enabled = false });
			if (Reverie::MenuItem(_gui, "Save Scene", { .shortcut = "Ctrl+S" })) SaveScene();
			(void)Reverie::MenuItem(_gui, "Save Scene As...", { .shortcut = "Ctrl+Shift+S", .enabled = false });
			Reverie::Separator(_gui);
			if (Reverie::MenuItem(_gui, "Exit")) DoAfterSaving(requestExit);
		}
		if (const Reverie::MenuScope menu(_gui, "Edit"); menu)
		{
			(void)Reverie::MenuItem(_gui, "Undo", { .shortcut = "Ctrl+Z", .enabled = false });
			(void)Reverie::MenuItem(_gui, "Redo", { .shortcut = "Ctrl+Y", .enabled = false });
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

	void Editor::DrawSaveQuestion(Reverie::Context& _gui)
	{
		constexpr float Width = 320.0f;

		if (shouldAsk)
		{
			shouldAsk = false;
			const Reverie::Rect display = _gui.GetDisplayRect();
			_gui.OpenPopup(_gui.GetId("Save Question"), { display.x + (display.w - Width) * 0.5f, display.y + display.h * 0.35f, Width, 0.0f });
		}

		// 바깥을 누르거나 Esc를 눌러 닫으면 취소다
		const Reverie::PopupScope popup(_gui, "Save Question", { .minWidth = Width });
		if (!popup) return;

		const std::string question = "Save the changes to " + std::string(ToStdView(scenePath.GetFileName())) + "?";
		Reverie::Text(_gui, question);
		Reverie::Separator(_gui);
		if (Reverie::MenuItem(_gui, "Save") && SaveScene()) nextAction = Move(askedAction);
		if (Reverie::MenuItem(_gui, "Don't Save")) nextAction = Move(askedAction);
		(void)Reverie::MenuItem(_gui, "Cancel");
	}

	void Editor::HandleShortcuts(Reverie::Context& _gui)
	{
		if (_gui.TakeShortcut("Ctrl+S")) SaveScene();
		if (_gui.TakeShortcut("Ctrl+N")) DoAfterSaving([this]() { NewScene(); });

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
