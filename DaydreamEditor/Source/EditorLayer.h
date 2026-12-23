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
		EditorLayer();

		virtual void OnAttach() override;
		virtual void OnUpdate(Float32 _deltaTime) override;
		virtual void OnImGuiRender() override;
		virtual void OnGuiRender(Reverie::Context& _gui) override;
		virtual void OnDetach() override;
		virtual void OnEvent(Event& _event) override;

		bool OnKeyPressed(KeyPressedEvent& _e);
		bool OnMouseButtonPressed(MouseButtonPressedEvent& _e);
		bool OnMouseButtonReleased(MouseButtonReleasedEvent& _e);

		void CreateProject();

		void BeginDockspace();

		void UpdateViewportSize();
		void HandleViewportDrop(Reverie::Context& _gui);

		Pair<Int32, Int32> GetViewportMousePos();
	private:
		Vector2 mainWindowSize;
		Vector2 viewportSize;
		Vector2 viewportBounds[2];

		bool isViewportVisible = false; // 다른 탭에 가려지지 않았다
		bool isViewportHovered = false;
		bool isViewportFocused = false;

		bool isGuizmoInteract = false;
		bool viewportShouldResize = true;

		bool isViewControlled = false;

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

		UInt32 guizmoType = -1;
	};
}
