#include "Editor.h"

#include "ReverieGUI/ReverieGUI.h"

#include "Daydream/Scene/Components/LightComponents.h"
#include "Daydream/Scene/Components/SkyComponent.h"

namespace Daydream
{
	namespace
	{
		constexpr Float32 SaveInterval = 1.0f;   // 초. 에디터가 갑자기 꺼져도 배치가 남도록 끌 때만이 아니라 중간에도 저장한다
	}

	Editor::Editor(Engine& _engine, ConsolePanel& _consolePanel, const ComponentList& _components, const EditorSettings& _settings, bool _keepsSettings)
		: window(_engine.GetWindow()), assetManager(_engine.GetAssetManager()), input(_engine.GetWindow()), gui(_engine.GetGuiContext()), requestExit([&_engine]() { _engine.RequestExit(); }), keepsSettings(_keepsSettings), savedSettings(_settings)
	{
		editorCamera = MakeUnique<EditorCamera>();
		editorCamera->SetPosition({ 0.0f,0.0f,-2.0f });

		activeScene = MakeUnique<Scene>();
		activeScene->name = "MainScene";

		sceneRenderer = MakeUnique<SceneRenderer>(assetManager);

		viewProjMat = ConstantBuffer::Create(sizeof(Daydream::Matrix4x4));

		CreateDefaultScene();

		viewportPanel = MakeUnique<ViewportPanel>(activeScene.Get(), editorCamera.Get(), sceneRenderer.Get(), assetManager);
		propertyPanel = MakeUnique<PropertyPanel>(activeScene.Get(), _components, assetManager);
		sceneHierarchyPanel = MakeUnique<SceneHierarchyPanel>();
		sceneHierarchyPanel->SetCurrentContext(activeScene.Get());
		assetBrowserPanel = MakeUnique<AssetBrowserPanel>(assetManager);
		renderGraphPanel = MakeUnique<RenderGraphPanel>(*sceneRenderer->GetRenderGraph());

		editorPanels.Add(&_consolePanel);
		editorPanels.Add(viewportPanel.Get());
		editorPanels.Add(propertyPanel.Get());
		editorPanels.Add(sceneHierarchyPanel.Get());
		editorPanels.Add(assetBrowserPanel.Get());
		editorPanels.Add(renderGraphPanel.Get());

		isTestOpen = _settings.isTestOpen;
		renderGraphPanel->SetOpen(_settings.isRenderGraphOpen);
		Renderer::SetVSync(&window, _settings.isVSync);
		if (!gui.LoadWindows(_settings.panelLayout)) SetDefaultDockLayout(gui);
	}

	Editor::~Editor()
	{
		SaveSettingsIfChanged();
	}

	void Editor::Update(Float32 _deltaTime)
	{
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

	void Editor::CreateDefaultScene()
	{
		Scene& scene = *activeScene;
		CreateEntity(scene, "Test");
		CreateEntity(scene, "Test2");

		//Cubemap Mesh
		//auto meshData = MeshGenerator::CreateCube(5.0f);

		/////////////////////////////////////////////////////////////////////////////////////

		CreateEntityFromModel(scene, assetManager, assetManager.GetAssetHandleByPath("Asset/Model/scene.gltf"));
		//CreateEntityFromModel(scene, assetManager, assetManager.GetAssetHandleByPath("Asset/Model/Ceberus/Cerberus_LP.FBX"));
		//CreateEntityFromModel(scene, assetManager, assetManager.GetAssetHandleByPath("Asset/Model/cerberusgun/scene.gltf"));

		////////////////////////Light////////////////////////////
		scene.store.Set(CreateEntity(scene, "Directional Light"), DirectionalLightComponent{});

		scene.store.Set(CreateEntity(scene, "Sky"), CreateDefaultSky());
		//lightBuffer = Daydream::ConstantBuffer::Create(sizeof(LightData));

		//material3d->SetConstantBuffer("Lights", lightBuffer);
	}

	void Editor::UpdateScene(Float32 _deltaTime)
	{
		if (const Vector2 size = viewportPanel->GetSize(); size.x >= 1.0f && size.y >= 1.0f)
		{
			editorCamera->UpdateAspectRatio(static_cast<UInt32>(size.x), static_cast<UInt32>(size.y));
		}
		editorCamera->Update(input);
		sceneHierarchyPanel->Update();
		//Matrix4x4 mat = editorCamera->GetViewProjectionMatrix();
		//Renderer::UpdateConstantBuffer(viewProjMat, mat);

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
		sceneRenderer->RenderScene(sceneData);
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
			(void)Reverie::MenuItem(_gui, "New Project", { .shortcut = "Ctrl+N", .enabled = false });
			(void)Reverie::MenuItem(_gui, "Open Project...", { .shortcut = "Ctrl+O", .enabled = false });
			(void)Reverie::MenuItem(_gui, "Save Scene", { .shortcut = "Ctrl+S", .enabled = false });
			(void)Reverie::MenuItem(_gui, "Save Scene As...", { .shortcut = "Ctrl+Shift+S", .enabled = false });
			Reverie::Separator(_gui);
			if (Reverie::MenuItem(_gui, "Exit")) requestExit();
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
			if (Reverie::MenuItem(_gui, "VSync", { .checked = window.IsVSync() })) Renderer::SetVSync(&window, !window.IsVSync());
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
