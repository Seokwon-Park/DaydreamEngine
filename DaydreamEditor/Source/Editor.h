#pragma once

#include <Daydream.h>
#include "EditorPanels/SceneHierarchyPanel.h"
#include "EditorPanels/ViewportPanel.h"
#include "EditorPanels/ConsolePanel.h"
#include "EditorPanels/PropertyPanel.h"
#include "EditorPanels/AssetBrowserPanel.h"
#include "EditorPanels/RenderGraphPanel.h"
#include "EditorCamera.h"
#include "EditorSettings.h"

namespace Daydream
{
	enum class EditorMode
	{
		Edit,
		Play,
	};

	class Editor
	{
	public:
		// 앞의 셋은 에디터보다 오래 살아야 한다. 콘솔 패널은 엔진이 시작하면서 남기는 로그부터 모으려고 밖에서 먼저 만든다.
		// _keepsSettings면 바뀐 설정을 파일에 저장한다
		Editor(Engine& _engine, ConsolePanel& _consolePanel, const ComponentList& _components, const EditorSettings& _settings, bool _keepsSettings);
		~Editor();

		Editor(const Editor&) = delete;
		Editor& operator=(const Editor&) = delete;

		// 씬을 갱신하고 그린 뒤 패널을 그린다. Engine의 BeginFrame과 EndFrame 사이에서 부른다
		void Update(Float32 _deltaTime);
	private:
		void CreateDefaultScene();
		void UpdateScene(Float32 _deltaTime);
		void DrawGui();
		void HandleShortcuts(Reverie::Context& _gui);

		EditorSettings GetSettings() const;
		void SaveSettingsIfChanged();

		void SetDefaultDockLayout(Reverie::Context& _gui);
		void DrawMenuBar(Reverie::Context& _gui);
		void DrawTestWindow(Reverie::Context& _gui);

		DaydreamWindow& window;
		AssetManager& assetManager;
		Input input;
		Reverie::Context& gui;
		Function<void()> requestExit;   // 메뉴에서 끝내기를 골랐을 때 부른다

		bool isTestOpen = true;
		bool keepsSettings = false;
		EditorSettings savedSettings;       // 파일에 있는 것
		Float32 timeUntilSave = 0.0f;
		Float32 smoothedFrameTime = 0.0f;

		UniquePtr<SceneRenderer> sceneRenderer;

		UniquePtr<VertexBuffer> cubeVBO;
		UniquePtr<IndexBuffer> cubeIBO;

		SharedPtr<Sampler> sampler;
		UniquePtr<Texture2D> texture;

		UniquePtr<ConstantBuffer> viewProjMat;

		GraphicsPipelineState* depthPSO;
		GraphicsPipelineState* gBufferPSO;
		GraphicsPipelineState* deferredLightingPSO;
		GraphicsPipelineState* pso;
		GraphicsPipelineState* pso3d;
		GraphicsPipelineState* skyboxPipeline;
		GraphicsPipelineState* equirectangleToCubePipeline;
		GraphicsPipelineState* maskPSO;

		SharedPtr<Mesh> cubeMesh;
				
		UniquePtr<Scene> activeScene;

		UniquePtr<EditorCamera> editorCamera;
		SharedPtr<Project> currentProject;

		UInt32 viewIndex = 0;

		//Panels
		Array<UIPanel*> editorPanels;

		UniquePtr<ViewportPanel> viewportPanel;
		UniquePtr<PropertyPanel> propertyPanel;
		UniquePtr<SceneHierarchyPanel> sceneHierarchyPanel;
		UniquePtr<AssetBrowserPanel> assetBrowserPanel;
		UniquePtr<RenderGraphPanel> renderGraphPanel;
	};
}
