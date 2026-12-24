#pragma once

#include <Daydream.h>
#include "EditorPanels/SceneHierarchyPanel.h"
#include "EditorPanels/ViewportPanel.h"
#include "EditorPanels/ConsolePanel.h"
#include "EditorPanels/PropertyPanel.h"
#include "EditorPanels/AssetBrowserPanel.h"
#include "EditorCamera.h"

#include "Daydream/Event/KeyEvent.h"


namespace Daydream
{
	enum class EditorMode
	{
		Edit,
		Play,
	};

	struct EntityInfo
	{
		UInt32 dummy[2]{};
		UInt32 entityID;
		Int32 thickness;
	};

	class Editor
	{
	public:
		// 둘 다 에디터보다 오래 살아야 한다. 콘솔 패널은 엔진이 시작하면서 남기는 로그부터 모으려고 밖에서 먼저 만든다
		Editor(Engine& _engine, ConsolePanel& _consolePanel);

		Editor(const Editor&) = delete;
		Editor& operator=(const Editor&) = delete;

		// 씬을 갱신하고 그린 뒤 패널을 그린다. Engine의 BeginFrame과 EndFrame 사이에서 부른다
		void Update(Float32 _deltaTime);
	private:
		void CreateDefaultScene();
		void UpdateScene(Float32 _deltaTime);
		void DrawGui();

		void OnEvent(Event& _event);
		bool OnKeyPressed(KeyPressedEvent& _e);

		void SetDefaultDockLayout(Reverie::Context& _gui);
		void DrawMenuBar(Reverie::Context& _gui);
		void DrawTestWindow(Reverie::Context& _gui);

		Input input;
		Reverie::Context& gui;
		Function<void()> requestExit;   // 메뉴에서 끝내기를 골랐을 때 부른다

		bool isDockLayoutSet = false;
		bool isTestOpen = true;
		Float32 smoothedFrameTime = 0.0f;

		UniquePtr<SceneRenderer> sceneRenderer;

		UniquePtr<VertexBuffer> cubeVBO;
		UniquePtr<IndexBuffer> cubeIBO;

		SharedPtr<Sampler> sampler;
		UniquePtr<Texture2D> texture;

		UniquePtr<ConstantBuffer> viewProjMat;
		EntityInfo info;
		UniquePtr<ConstantBuffer> entityBuffer;

		GraphicsPipelineState* depthPSO;
		GraphicsPipelineState* gBufferPSO;
		GraphicsPipelineState* deferredLightingPSO;
		GraphicsPipelineState* pso;
		GraphicsPipelineState* pso3d;
		GraphicsPipelineState* skyboxPipeline;
		GraphicsPipelineState* equirectangleToCubePipeline;
		GraphicsPipelineState* maskPSO;

		SharedPtr<Mesh> cubeMesh;
		SharedPtr<Model> model;
				
		UniquePtr<Scene> activeScene;

		UniquePtr<EditorCamera> editorCamera;
		SharedPtr<Project> currentProject;

		UniquePtr<AssetManager> editorAssetManager;

		UInt32 viewIndex = 0;

		//Panels
		Array<UIPanel*> editorPanels;

		UniquePtr<ViewportPanel> viewportPanel;
		UniquePtr<PropertyPanel> propertyPanel;
		UniquePtr<SceneHierarchyPanel> sceneHierarchyPanel;
		UniquePtr<AssetBrowserPanel> assetBrowserPanel;
	};
}
