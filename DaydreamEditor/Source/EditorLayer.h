#pragma once

#include <Daydream.h>
#include "EditorPanels/SceneHierarchyPanel.h"
#include "EditorPanels/ViewportPanel.h"
#include "EditorPanels/ConsolePanel.h"
#include "EditorPanels/PropertyPanel.h"
#include "EditorPanels/AssetBrowserPanel.h"
#include "EditorPanels/SkyboxPanel.h"
#include "EditorCamera.h"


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

	class EditorLayer : public Layer
	{
	public:
		// 콘솔 패널은 엔진이 초기화되면서 남기는 로그부터 모으려고 먼저 만들어서 넘긴다
		EditorLayer(UniquePtr<ConsolePanel> _consolePanel, DaydreamWindow& _window, Function<void()> _requestExit);

		virtual void OnAttach() override;
		virtual void OnUpdate(Float32 _deltaTime) override;
		virtual void OnImGuiRender() override;
		virtual void OnGuiRender(Reverie::Context& _gui) override;
		virtual void OnDetach() override;
		virtual void OnEvent(Event& _event) override;

		bool OnKeyPressed(KeyPressedEvent& _e);
	private:
		void SetDefaultDockLayout(Reverie::Context& _gui);
		void DrawMenuBar(Reverie::Context& _gui);
		void DrawTestWindow(Reverie::Context& _gui);

		Input input;
		Function<void()> requestExit;   // 메뉴에서 끝내기를 골랐을 때 부른다

		bool isDockLayoutSet = false;
		bool isTestOpen = true;
		bool isSkyboxOpen = false;
		bool isImGuiDemoOpen = false;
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

		UniquePtr<ConsolePanel> consolePanel;
		UniquePtr<ViewportPanel> viewportPanel;
		UniquePtr<PropertyPanel> propertyPanel;
		UniquePtr<SceneHierarchyPanel> sceneHierarchyPanel;
		UniquePtr<AssetBrowserPanel> assetBrowserPanel;
		UniquePtr<SkyboxPanel> skyboxPanel;
	};
}
