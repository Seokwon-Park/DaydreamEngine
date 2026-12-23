#include "EditorLayer.h"
#include "imgui/imgui.h"

#include "ReverieGUI/ReverieGUI.h"

#include "Daydream/Scene/Components/LightComponent.h"
//#include "Daydream/Scene/Components/ModelRendererComponent.h"
#include "Daydream/Scene/Components/MeshRendererComponent.h"

namespace Daydream
{
	EditorLayer::EditorLayer()
		:Layer("Editor Layer")
	{
		// 엔진이 초기화되면서 남기는 로그부터 모은다
		consolePanel = MakeUnique<ConsolePanel>();
	}

	void EditorLayer::OnAttach()
	{
		//AssetManager::LoadAssetMetadataFromDirectory("Resource");

		editorCamera = MakeUnique<EditorCamera>();
		editorCamera->SetPosition({ 0.0f,0.0f,-2.0f });

		activeScene = MakeUnique<Scene>("MainScene");

		sceneRenderer = MakeUnique<SceneRenderer>();

		viewProjMat = ConstantBuffer::Create(sizeof(Daydream::Matrix4x4));

		entityBuffer = ConstantBuffer::Create(sizeof(EntityInfo));
		info.entityID = 0;
		info.thickness = 3;

		RenderingInfo renderingInfo{};

		///////////////////////////////////////////////////////
		auto entity = activeScene->GetEntity(activeScene->CreateGameEntity());
		entity->SetName("Test");

		auto entity2 = activeScene->GetEntity(activeScene->CreateGameEntity());
		entity2->SetName("Test2");

		//Cubemap Mesh
		//auto meshData = MeshGenerator::CreateCube(5.0f);

		/////////////////////////////////////////////////////////////////////////////////////

		activeScene->CreateGameEntityFromModel(AssetManager::GetAssetHandleByPath("Asset/Model/scene.gltf"));
		//activeScene->CreateGameEntityFromModel(AssetManager::GetAssetHandleByPath("Asset/Model/Ceberus/Cerberus_LP.FBX"));
		//activeScene->CreateGameEntityFromModel(AssetManager::GetAssetHandleByPath("Asset/Model/cerberusgun/scene.gltf"));

		ModelRendererComponent* component = entity->AddComponent<ModelRendererComponent>();
		component->SetModel(model.Get());

		//ModelRendererComponent* component2 = entity2->AddComponent<ModelRendererComponent>();
		//component2->SetModel(AssetManager::GetAssetByPath<Model>("Asset/Model/cerberusgun/scene.gltf"));

		//MeshRendererComponent* component3 = entity->AddComponent<MeshRendererComponent>();

		////////////////////////Light////////////////////////////
		auto lightEntity = activeScene->GetEntity(activeScene->CreateGameEntity("Directional Light"));
		lightEntity->AddComponent<LightComponent>();
		//lightBuffer = Daydream::ConstantBuffer::Create(sizeof(LightData));

		//material3d->SetConstantBuffer("Lights", lightBuffer);

		viewportPanel = MakeUnique<ViewportPanel>(activeScene.Get(), editorCamera.Get(), sceneRenderer.Get());
		propertyPanel = MakeUnique<PropertyPanel>();
		sceneHierarchyPanel = MakeUnique<SceneHierarchyPanel>();
		sceneHierarchyPanel->SetCurrentContext(activeScene.Get());
		assetBrowserPanel = MakeUnique<AssetBrowserPanel>();
		skyboxPanel = MakeUnique<SkyboxPanel>();
		skyboxPanel->SetSkybox(activeScene->GetSkybox());

		editorPanels.Add(consolePanel.Get());
		editorPanels.Add(viewportPanel.Get());
		editorPanels.Add(propertyPanel.Get());
		editorPanels.Add(sceneHierarchyPanel.Get());
		editorPanels.Add(assetBrowserPanel.Get());

		// 메인 창에는 ImGui 창이 없으므로 메인 창의 키 입력을 ImGui가 막지 않게 한다
		Application::GetInstance().GetImGuiLayer()->BlockEvents(false);
	}

	void EditorLayer::OnUpdate(Float32 _deltaTime)
	{
		// 씬은 늘 같은 크기로 그려서 뷰포트에 맞춰 늘린다. 늘어난 만큼 넓게 그려야 찌그러지지 않는다
		if (const Vector2 size = viewportPanel->GetSize(); size.x >= 1.0f && size.y >= 1.0f)
		{
			editorCamera->UpdateAspectRatio(static_cast<UInt32>(size.x), static_cast<UInt32>(size.y));
		}
		editorCamera->Update(_deltaTime);
		sceneHierarchyPanel->Update();
		//Matrix4x4 mat = editorCamera->GetViewProjectionMatrix();
		//Renderer::UpdateConstantBuffer(viewProjMat, mat);

		if (viewportPanel->IsControllingCamera())
		{
			editorCamera->ControlCameraView(_deltaTime);
		}

		info.entityID = 0;
		GameEntity* entity = sceneHierarchyPanel->GetSelectedEntity();
		if (entity != nullptr)
		{
			info.entityID = entity->GetHandle().GetID();
		}
		Renderer::UpdateConstantBuffer(entityBuffer.Get(), info);

		activeScene->Update(_deltaTime);

		SceneData sceneData;
		sceneData.cameraData = editorCamera->GetCameraData();
		sceneData.scene = activeScene.Get();
		sceneData.width = 1920;
		sceneData.height = 1080;
		sceneRenderer->RenderScene(sceneData);
		//RenderGraph renderGraph;
		//RenderGraphResourceDesc desc{};

		//RenderFormat format;
		//UInt32 width;
		//UInt32 height;
		//RenderGraphResourceHandle depthResource = renderGraph.AddResource("Depth", desc);
		//RenderGraphResourceHandle gBufferResource = renderGraph.AddResource("Position", desc);
		//RenderGraphResourceHandle maskResource = renderGraph.AddResource("Mask", desc);
		//RenderGraphResourceHandle finalResource = renderGraph.AddResource("Final", desc);

		//RenderGraphPassHandle depthPass = renderGraph.AddPass("DepthPass", [this]()
		//	{


		//		//Renderer::BeginRenderPass(depthRenderPass, depthFramebuffer);
		//		Renderer::BindPipelineState(depthPSO);
		//		if (activeScene->GetLightComponent())
		//		{
		//			Renderer::SetConstantBuffer("LightSpace", activeScene->GetLightComponent()->GetLight().lightViewProjectionBuffer);
		//		}
		//		for (const auto entityHandle : activeScene->GetAllEntities())
		//		{
		//			GameEntity* entity = activeScene->GetEntity(entityHandle);

		//			MeshRendererComponent* meshRenderer = entity->GetComponent<MeshRendererComponent>();
		//			if (meshRenderer)
		//			{
		//				Renderer::SetConstantBuffer("World", meshRenderer->GetWorldMatrixConstantBuffer());
		//				auto mesh = AssetManager::GetAsset<Mesh>(meshRenderer->GetMesh());
		//				if (mesh)
		//				{
		//					Renderer::BindMesh(mesh);
		//					Renderer::DrawIndexed(mesh->GetIndexCount());
		//				}
		//			}
		//		}
		//		//Renderer::EndRenderPass(depthRenderPass);
		//	});
		//renderGraph.Write(depthPass, depthResource);

		//RenderGraphPassHandle gBufferPass = renderGraph.AddPass("GBufferPass", [this]()
		//	{
		//		//Renderer::Submit(squareIB->GetCount());
		//		//Renderer::BeginRenderPass(gBufferRenderPass, gBufferFramebuffer);
		//		Renderer::BindPipelineState(gBufferPSO);
		//		Renderer::SetConstantBuffer("Camera", editorCamera->GetViewProjectionConstantBuffer());
		//		for (const auto entityHandle : activeScene->GetAllEntities())
		//		{
		//			GameEntity* entity = activeScene->GetEntity(entityHandle);
		//			MeshRendererComponent* meshRenderer = entity->GetComponent<MeshRendererComponent>();
		//			if (meshRenderer == nullptr) continue;
		//			Renderer::SetConstantBuffer("World", meshRenderer->GetWorldMatrixConstantBuffer());
		//			Renderer::SetConstantBuffer("Entity", meshRenderer->GetEntityHandleConstantBuffer());
		//			auto mesh = AssetManager::GetAsset<Mesh>(meshRenderer->GetMesh());
		//			auto material = AssetManager::GetAsset<Material>(meshRenderer->GetMaterial());
		//			if (mesh && material)
		//			{
		//				Renderer::BindMesh(mesh);
		//				Renderer::BindMaterial(material);
		//				Renderer::DrawIndexed(mesh->GetIndexCount());
		//			}
		//		}
		//		//Renderer::EndRenderPass(gBufferRenderPass);
		//	});

		//renderGraph.Read(gBufferPass, depthResource);
		//renderGraph.Write(gBufferPass, gBufferResource);

		//RenderGraphPassHandle maskPass = renderGraph.AddPass("MaskPass", [this]()
		//	{
		//		GameEntity* selectedEntity = sceneHierarchyPanel->GetSelectedEntity(); // 선택된 객체 가져오기

		//		//Renderer::BeginRenderPass(maskRenderPass, maskFramebuffer);
		//		if (selectedEntity != nullptr)
		//		{
		//			MeshRendererComponent* meshRenderer = selectedEntity->GetComponent<MeshRendererComponent>();
		//			if (meshRenderer != nullptr)
		//			{
		//				auto mesh = AssetManager::GetAsset<Mesh>(meshRenderer->GetMesh());

		//				Renderer::BindPipelineState(maskPSO);
		//				Renderer::SetConstantBuffer("World", meshRenderer->GetWorldMatrixConstantBuffer());
		//				Renderer::SetConstantBuffer("Camera", editorCamera->GetViewProjectionConstantBuffer());
		//				if (mesh)
		//				{
		//					Renderer::BindMesh(mesh);
		//					Renderer::DrawIndexed(mesh->GetIndexCount());
		//				}
		//			}
		//		}
		//		//Renderer::EndRenderPass(maskRenderPass);
		//	});

		//renderGraph.Read(maskPass, depthResource);
		//renderGraph.Write(maskPass, maskResource);
		//RenderGraphPassHandle lightingPass = renderGraph.AddPass("DeferredLightingPass", [this]()
		//	{
		//		//Renderer::BeginRenderPass(renderPass, viewportFramebuffer);

		//		Renderer::BindPipelineState(deferredLightingPSO);
		//		//Renderer::SetTextureView("PositionTexture", gBufferFramebuffer->GetColorAttachmentTexture(0));
		//		//Renderer::SetTextureView("NormalTexture", gBufferFramebuffer->GetColorAttachmentTexture(1));
		//		//Renderer::SetTextureView("AlbedoTexture", gBufferFramebuffer->GetColorAttachmentTexture(2));
		//		//Renderer::SetTextureView("RMAOTexture", gBufferFramebuffer->GetColorAttachmentTexture(3));
		//		//Renderer::SetTextureView("BRDFLUT", Renderer::GetSkybox()->GetBRDF());
		//		//Renderer::SetTextureView("EntityIDTexture", gBufferFramebuffer->GetColorAttachmentTexture(4));
		//		//Renderer::SetTextureView("OutlineTexture", maskFramebuffer->GetColorAttachmentTexture(0));
		//		//Renderer::SetTextureView("DepthTexture", depthFramebuffer->GetDepthAttachmentTexture());
		//		Renderer::SetConstantBuffer("Lights", activeScene->GetLightConstantBuffer());
		//		Renderer::SetConstantBuffer("EditorData", entityBuffer);
		//		//Renderer::SetTextureCube("IrradianceTexture", Renderer::GetSkybox()->GetIrradianceTexture());
		//		//Renderer::SetTextureCube("Prefilter", Renderer::GetSkybox()->GetPrefilterTexture());
		//		//deferredLightingMaterial->Bind();
		//		Renderer::BindMesh(ResourceManager::GetResource<Mesh>("Quad"));
		//		Renderer::DrawIndexed(ResourceManager::GetResource<Mesh>("Quad")->GetIndexCount());

		//		////pso3d->Bind();
		//		////activeScene->Update(_deltaTime);

		//		if (skyboxPanel->IsUsingSkybox())
		//		{
		//			Renderer::BindPipelineState(skyboxPipeline);
		//			Renderer::BindMesh(cubeMesh);
		//			Renderer::SetConstantBuffer("Camera", viewProjMat);
		//			//Renderer::SetTextureCube("TextureCubemap", activeScene->GetSkybox()->GetSkyboxTexture());
		//			Renderer::DrawIndexed(cubeMesh->GetIndexCount());
		//		}
		//		//Renderer::EndRenderPass(renderPass);
		//	});

		//renderGraph.Read(lightingPass, depthResource);
		//renderGraph.Read(lightingPass, gBufferResource);
		//renderGraph.Read(lightingPass, maskResource);
		//renderGraph.Write(lightingPass, finalResource);

		//if (renderGraph.Compile())
		//{
		//	renderGraph.Execute();
		//}
	}

	void EditorLayer::OnGuiRender(Reverie::Context& _gui)
	{
		// 배치는 다음 프레임부터 적용되므로 그때부터 그린다
		if (!isDockLayoutSet)
		{
			SetDefaultDockLayout(_gui);
			isDockLayoutSet = true;
			return;
		}

		_gui.BeginLayout("Main", _gui.GetDisplayRect(), { .direction = Reverie::Direction::Column, .style = { .background = _gui.GetTheme().background } });
		DrawMenuBar(_gui);
		Reverie::DockSpace(_gui);
		_gui.EndLayout();

		GameEntity* selectedEntity = sceneHierarchyPanel->GetSelectedEntity();
		propertyPanel->SetSelectedEntity(selectedEntity);
		viewportPanel->SetSelectedEntity(selectedEntity);
		for (UIPanel* panel : editorPanels)
		{
			panel->OnGuiRender(_gui);
		}
		if (isTestOpen) DrawTestWindow(_gui);
	}

	void EditorLayer::SetDefaultDockLayout(Reverie::Context& _gui)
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

	void EditorLayer::DrawMenuBar(Reverie::Context& _gui)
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
			if (Reverie::MenuItem(_gui, "Exit")) Application::GetInstance().RequestExit();
		}
		if (const Reverie::MenuScope menu(_gui, "Edit"); menu)
		{
			(void)Reverie::MenuItem(_gui, "Undo", { .shortcut = "Ctrl+Z", .enabled = false });
			(void)Reverie::MenuItem(_gui, "Redo", { .shortcut = "Ctrl+Y", .enabled = false });
		}
		if (const Reverie::MenuScope menu(_gui, "View"); menu)
		{
			(void)Reverie::MenuItem(_gui, "RenderGraphEditor", { .enabled = false });
			Reverie::Separator(_gui);
			if (Reverie::MenuItem(_gui, "Test", { .checked = isTestOpen })) isTestOpen = !isTestOpen;
			if (Reverie::MenuItem(_gui, "Skybox (ImGui)", { .checked = isSkyboxOpen })) isSkyboxOpen = !isSkyboxOpen;
			if (Reverie::MenuItem(_gui, "ImGui Demo", { .checked = isImGuiDemoOpen })) isImGuiDemoOpen = !isImGuiDemoOpen;
			Reverie::Separator(_gui);
			if (Reverie::MenuItem(_gui, "Reset Layout")) SetDefaultDockLayout(_gui);
		}
	}

	void EditorLayer::DrawTestWindow(Reverie::Context& _gui)
	{
		// 프레임마다 흔들리지 않게 고른다
		smoothedFrameTime = smoothedFrameTime > 0.0f ? Math::Lerp(smoothedFrameTime, _gui.GetDeltaTime(), 0.02f) : _gui.GetDeltaTime();

		const Reverie::WindowScope window(_gui, "Test", { .rect = { 900.0f, 80.0f, 340.0f, 420.0f }, .open = &isTestOpen });
		if (!window) return;

		char text[32];
		snprintf(text, sizeof(text), "FPS: %.1f", smoothedFrameTime > 0.0f ? 1.0f / smoothedFrameTime : 0.0f);
		Reverie::Text(_gui, text);

		const Reverie::Size width = Reverie::Size::Fixed(viewportPanel->GetSize().x / 3.0f);
		const Reverie::Size height = Reverie::Size::Fixed(viewportPanel->GetSize().y / 3.0f);
		Reverie::Image(_gui, AssetManager::GetAssetByPath<Texture2D>("Resource/skybox.hdr")->GetDefaultSRV()->GetGuiTextureId(), width, height);
		Reverie::Image(_gui, sceneRenderer->GetShadowMapView()->GetGuiTextureId(), width, height);
	}

	void EditorLayer::OnImGuiRender()
	{
		// 메인 창은 ReverieGUI가 다 덮으므로, 아직 ImGui로 그리는 것은 별도의 OS 창에 띄운다
		ImGuiWindowClass separateWindow;
		separateWindow.ViewportFlagsOverrideSet = ImGuiViewportFlags_NoAutoMerge;
		if (isSkyboxOpen)
		{
			ImGui::SetNextWindowClass(&separateWindow);
			skyboxPanel->OnImGuiRender();
		}
		if (isImGuiDemoOpen)
		{
			ImGui::SetNextWindowClass(&separateWindow);
			ImGui::ShowDemoWindow(&isImGuiDemoOpen);
		}
	}

	void EditorLayer::OnDetach()
	{
		//viewportPanel = nullptr;
		//propertyPanel = nullptr;
		//sceneHierarchyPanel = nullptr;
		//assetBrowserPanel = nullptr;
		//skyboxPanel = nullptr;
		//viewportFramebuffer = nullptr;
	}

	void EditorLayer::OnEvent(Event& _event)
	{
		EventDispatcher dispatcher(_event);
		dispatcher.Dispatch<KeyPressedEvent>(BIND_EVENT_FN(EditorLayer::OnKeyPressed));
	}

	bool EditorLayer::OnKeyPressed(KeyPressedEvent& _event)
	{
		if (viewportPanel->IsControllingCamera())
		{
			return true;
		}

		switch (_event.GetKeyCode())
		{
		case Key::D1:
		{
			viewIndex = 0;
			break;
		}
		case Key::D2:
		{
			viewIndex = 1;
			break;
		}
		case Key::D3:
		{
			viewIndex = 2;
			break;
		}
		case Key::D4:
		{
			viewIndex = 3;
			break;
		}
		case Key::D5:
		{
			viewIndex = 4;
			break;
		}



		case Key::Q:
		{
			viewportPanel->SetGizmoMode(GizmoMode::None);
			break;
		}
		case Key::W:
		{
			viewportPanel->SetGizmoMode(GizmoMode::Translate);
			break;
		}
		case Key::E:
		{
			viewportPanel->SetGizmoMode(GizmoMode::Rotate);
			break;
		}
		case Key::R:
		{
			viewportPanel->SetGizmoMode(GizmoMode::Scale);
			break;
		}
		}
		return false;
	}
}
