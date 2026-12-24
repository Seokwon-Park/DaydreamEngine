#include "DaydreamPCH.h"
#include "SceneRenderer.h"

#include "Renderer.h"
#include "Daydream/Scene/Components/TransformComponent.h"
#include "Daydream/Scene/Components/LightComponents.h"
#include "Daydream/Scene/Components/MeshRendererComponent.h"
#include "Daydream/Scene/Components/SkyComponent.h"
#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	SceneRenderer::SceneRenderer()
	{
		renderGraph = MakeUnique<RenderGraph>();
		skyboxMesh = AssetManager::GetAsset<Mesh>(AssetDefaults::SkyboxSphereHandle);

		Texture2DDesc desc;
		desc.width = 1;
		desc.height = 1;
		desc.format = RenderFormat::R8G8B8A8_UNORM;
		desc.textureUsage = TextureUsage::RenderTarget | TextureUsage::ShaderResource;
		result.texture = Texture2D::Create(desc);
		result.texture->SetSampler(SamplerDesc::ClampToEdge());

		TextureViewDesc rtvDesc{};
		rtvDesc.type = TextureViewType::RenderTarget;
		rtvDesc.baseMip = 0;
		rtvDesc.mipLevels = 1;
		rtvDesc.baseLayer = 0;
		rtvDesc.layerCount = 1;
		result.renderTargetView = TextureView::Create(result.texture.Get(), rtvDesc);

		//TextureViewDesc srvDesc{};
		//srvDesc.type = TextureViewType::ShaderResource;
		//srvDesc.baseMip = 0;
		//srvDesc.mipLevels = 1;
		//srvDesc.baseLayer = 0;
		//srvDesc.layerCount = 1;
		//result.shaderResourceView = TextureView::Create(result.texture.get(), srvDesc);

		desc.width = 2048;
		desc.height = 2048;
		desc.format = RenderFormat::R24G8_TYPELESS;
		desc.textureUsage = TextureUsage::DepthStencil | TextureUsage::ShaderResource;
		shadowMap.texture = Texture2D::Create(desc);
		shadowMap.texture->SetSampler(SamplerDesc::ClampToEdge());

		TextureViewDesc dsvDesc{};
		dsvDesc.type = TextureViewType::DepthStencil;
		dsvDesc.baseMip = 0;
		dsvDesc.mipLevels = 1;
		dsvDesc.baseLayer = 0;
		dsvDesc.layerCount = 1;
		shadowMap.depthStencilView = TextureView::Create(shadowMap.texture.Get(), dsvDesc);

		//srvDesc.type = TextureViewType::ShaderResource;
		//srvDesc.format = RenderFormat::R24_UNORM_X8_TYPELESS;
		//srvDesc.baseMip = 0;
		//srvDesc.mipLevels = 1;
		//srvDesc.baseLayer = 0;
		//srvDesc.layerCount = 1;
		//shadowMap.shaderResourceView = TextureView::Create(shadowMap.texture.get(), srvDesc);
	}

	SceneRenderer::~SceneRenderer()
	{
		Renderer::GetTexturePool()->ReturnAllocation(result);
		Renderer::GetTexturePool()->ReturnAllocation(shadowMap);
	}

	void SceneRenderer::RenderScene(const SceneData& _sceneData)
	{
		UInt32 width = _sceneData.width;
		UInt32 height = _sceneData.height;

		ValidateResultTexture(width, height);

		Scene* scene = _sceneData.scene;
		CameraData cameraData = _sceneData.cameraData;
		cameraData.viewProj.viewMatrix.Transpose();
		cameraData.viewProj.projectionMatrix.Transpose();
		cameraData.viewProj.viewProjectionMatrix.Transpose();

		PrepareSky(scene);
		PrepareLighting(scene, cameraData);

		RenderGraphDrawList opaqueDrawList = CreateDrawListFromScene(_sceneData.scene, cameraData);

		ViewProjectionData skyboxViewProjection = _sceneData.cameraData.viewProj;

		skyboxViewProjection.viewMatrix[3][0] = 0.0f; // X 이동 제거
		skyboxViewProjection.viewMatrix[3][1] = 0.0f; // Y 이동 제거
		skyboxViewProjection.viewMatrix[3][2] = 0.0f; // Z 이동 제거

		skyboxViewProjection.viewProjectionMatrix = skyboxViewProjection.viewMatrix * skyboxViewProjection.projectionMatrix;

		skyboxViewProjection.viewMatrix.Transpose();
		skyboxViewProjection.projectionMatrix.Transpose();
		skyboxViewProjection.viewProjectionMatrix.Transpose();

		renderGraph->Reset();

		// Values the shaders pick up by name
		Skybox* skybox = Renderer::GetSkybox();
		renderGraph->SetConstant("Camera", cameraData.viewProj);
		renderGraph->SetConstant("LightViewProjection", lightViewProj);
		renderGraph->SetConstant("Lights", lightData);
		renderGraph->SetBuffer("DirectionalLights", directionalLights);
		renderGraph->SetBuffer("PointLights", pointLights);
		renderGraph->SetBuffer("SpotLights", spotLights);
		renderGraph->SetTexture("IrradianceTexture", skybox->GetIrradianceTexture());
		renderGraph->SetTexture("Prefilter", skybox->GetPrefilterTexture());
		renderGraph->SetTexture("BRDFLUT", skybox->GetBRDFTexture());
		renderGraph->SetTexture("TextureCubemap", skybox->GetSkyboxTexture());

		RenderGraphResourceHandle positionHandle = renderGraph->AddResource("PositionTexture", { RenderFormat::R16G16B16A16_FLOAT, width, height });
		RenderGraphResourceHandle albedoHandle = renderGraph->AddResource("AlbedoTexture", { RenderFormat::R8G8B8A8_UNORM, width, height });
		RenderGraphResourceHandle normalHandle = renderGraph->AddResource("NormalTexture", { RenderFormat::R16G16B16A16_FLOAT, width, height });
		RenderGraphResourceHandle rmaoHandle = renderGraph->AddResource("RMAOTexture", { RenderFormat::R8G8B8A8_UNORM, width, height });
		RenderGraphResourceHandle gbufferDepthHandle = renderGraph->AddResource("GBufferDepth", { RenderFormat::R24G8_TYPELESS, width, height });
		RenderGraphResourceHandle shadowDepthHandle = renderGraph->AddExternalWriteResource("DepthTexture", shadowMap);
		RenderGraphResourceHandle resultHandle = renderGraph->AddExternalWriteResource("Result", result);

		// Shadow
		RenderPassDesc shadowPassDesc{};
		shadowPassDesc.psoDesc.InitWithShaderPipeline(AssetManager::GetAsset<ShaderPipeline>(AssetDefaults::DepthPipelineHandle));
		shadowPassDesc.drawList = opaqueDrawList;
		RenderGraphPassHandle shadowPass = renderGraph->AddRenderPass("ShadowPass", shadowPassDesc);
		renderGraph->WriteDepthStencil(shadowPass, shadowDepthHandle);

		// GBuffer
		RenderPassDesc gBufferPassDesc{};
		gBufferPassDesc.psoDesc.InitWithShaderPipeline(AssetManager::GetAsset<ShaderPipeline>(AssetDefaults::GBufferPipelineHandle));
		gBufferPassDesc.drawList = opaqueDrawList;
		RenderGraphPassHandle gBufferPass = renderGraph->AddRenderPass("GBufferPass", gBufferPassDesc);
		renderGraph->Write(gBufferPass, positionHandle);
		renderGraph->Write(gBufferPass, normalHandle);
		renderGraph->Write(gBufferPass, albedoHandle);
		renderGraph->Write(gBufferPass, rmaoHandle);
		renderGraph->WriteDepthStencil(gBufferPass, gbufferDepthHandle);

		// Deferred lighting
		RenderPassDesc lightingPassDesc{};
		lightingPassDesc.psoDesc.InitWithShaderPipeline(AssetManager::GetAsset<ShaderPipeline>(AssetDefaults::DeferredPBRPipelineHandle));
		RenderGraphPassHandle lightingPass = renderGraph->AddRenderPass("DeferredLightingPass", lightingPassDesc);
		renderGraph->Read(lightingPass, positionHandle);
		renderGraph->Read(lightingPass, normalHandle);
		renderGraph->Read(lightingPass, albedoHandle);
		renderGraph->Read(lightingPass, rmaoHandle);
		renderGraph->Read(lightingPass, shadowDepthHandle);
		renderGraph->Write(lightingPass, resultHandle);

		// Skybox. Loads what the passes above wrote, so it runs after them.
		if (lightData.skyIntensity > 0.0f)
		{
			RenderPassDesc skyboxPassDesc{};
			skyboxPassDesc.psoDesc.InitWithShaderPipeline(AssetManager::GetAsset<ShaderPipeline>(AssetDefaults::EnvironmentPipelineHandle));
			skyboxPassDesc.drawList.AddDrawObject(skyboxMesh);
			skyboxPassDesc.overrides.SetConstant("Camera", skyboxViewProjection);
			skyboxPassDesc.overrides.SetConstant("Sky", Vector4(lightData.skyIntensity, 0.0f, 0.0f, 0.0f));
			RenderGraphPassHandle skyboxPass = renderGraph->AddRenderPass("SkyboxPass", skyboxPassDesc);
			renderGraph->Write(skyboxPass, resultHandle, AttachmentLoadOp::Load);
			renderGraph->WriteDepthStencil(skyboxPass, gbufferDepthHandle, AttachmentLoadOp::Load);
		}

		renderGraph->Compile();
		renderGraph->Execute();

		// The editor shows both as images.
		Renderer::TransitionTextureState(result.texture.Get(), ResourceState::ShaderResource);
		Renderer::TransitionTextureState(shadowMap.texture.Get(), ResourceState::ShaderResource);
	}
	 
	RenderGraphDrawList SceneRenderer::CreateDrawListFromScene(Scene* _scene, const CameraData& _cameraData)
	{
		RenderGraphDrawList drawList{};

		Vector3 cameraPos = _cameraData.transform.position;
		for (Entity entityHandle : _scene->GetAllEntities())
		{
			GameEntity* entity = _scene->GetEntity(entityHandle);
			MeshRendererComponent* meshRenderer = entity->GetComponent<MeshRendererComponent>();

			TransformComponent* transform = entity->GetComponent<TransformComponent>();

			if (meshRenderer)
			{
				Mesh* mesh = AssetManager::GetAsset<Mesh>(meshRenderer->GetMeshHandle());
				Material* material = AssetManager::GetAsset<Material>(meshRenderer->GetMaterialHandle());

				if (mesh && material)
				{
					Float32 distanceToCamera = Vector3::Distance(cameraPos, transform->GetTransform().position);

					drawList.AddDrawObject(mesh, material, transform->GetWorldMatrix(), distanceToCamera);
				}
			}
		}
		return drawList;
	}

	void SceneRenderer::PrepareSky(Scene* _scene)
	{
		const SkyComponent* sky = nullptr;
		UInt32 skyIndex = 0;
		_scene->store.ForEach<SkyComponent>([&](Entity _entity, const SkyComponent& _sky)
			{
				if (sky != nullptr && skyIndex < _entity.GetIndex()) return;

				sky = &_sky;
				skyIndex = _entity.GetIndex();
			});

		lightData.skyIntensity = 0.0f;
		Texture2D* panorama = sky ? AssetManager::GetAsset<Texture2D>(sky->panorama) : nullptr;
		if (panorama != nullptr)
		{
			Renderer::GetSkybox()->SetEnvironment(panorama);
			lightData.skyIntensity = sky->intensity;
		}
	}

	void SceneRenderer::PrepareLighting(Scene* _scene, const CameraData& _cameraData)
	{
		directionalLights.Clear();
		pointLights.Clear();
		spotLights.Clear();
		lightData.eyePos = _cameraData.transform.position;

		const auto getTransform = [_scene](Entity _entity) { return _scene->GetEntity(_entity)->GetComponent<TransformComponent>()->GetTransform(); };

		Entity shadowLight;
		UInt64 shadowLightPosition = 0;
		_scene->store.ForEach<DirectionalLightComponent>([&](Entity _entity, const DirectionalLightComponent& _light)
			{
				if (shadowLight.IsNull() || _entity.GetIndex() < shadowLight.GetIndex())
				{
					shadowLight = _entity;
					shadowLightPosition = directionalLights.Size();
				}
				directionalLights.Add({ .direction = getTransform(_entity).GetForward(), .intensity = _light.intensity, .color = _light.color });
			});

		_scene->store.ForEach<PointLightComponent>([&](Entity _entity, const PointLightComponent& _light)
			{
				pointLights.Add({ .position = getTransform(_entity).position, .range = _light.range, .color = _light.color, .intensity = _light.intensity });
			});

		_scene->store.ForEach<SpotLightComponent>([&](Entity _entity, const SpotLightComponent& _light)
			{
				const Transform transform = getTransform(_entity);
				spotLights.Add({
					.position = transform.position,
					.range = _light.range,
					.direction = transform.GetForward(),
					.intensity = _light.intensity,
					.color = _light.color,
					.innerConeCos = Math::CosDegree(_light.innerAngle),
					.outerConeCos = Math::CosDegree(_light.outerAngle) });
			});

		if (!shadowLight.IsNull())
		{
			// The shader uses the shadow map for the first directional light.
			std::swap(directionalLights[0], directionalLights[shadowLightPosition]);

			const Transform transform = getTransform(shadowLight);
			lightViewProj.viewMatrix = Matrix4x4::CreateLookToLH(-transform.GetForward() * 10.0f, transform.GetForward(), transform.GetUp());
			lightViewProj.projectionMatrix = Matrix4x4::CreateOrthographicLH(-20.0f, 20.0f, -20.0f, 20.0f, -200.0f, 200.0f);
			lightViewProj.viewProjectionMatrix = lightViewProj.viewMatrix * lightViewProj.projectionMatrix;
			lightViewProj.viewMatrix.Transpose();
			lightViewProj.projectionMatrix.Transpose();
			lightViewProj.viewProjectionMatrix.Transpose();
		}

		lightData.dirLightCount = static_cast<UInt32>(directionalLights.Size());
		lightData.pointLightCount = static_cast<UInt32>(pointLights.Size());
		lightData.spotLightCount = static_cast<UInt32>(spotLights.Size());
	}

	void SceneRenderer::ValidateResultTexture(UInt32 width, UInt32 height)
	{
		//만약 요구하는 크기와 현재 씬렌더러의 크기가 다르면
		if (result.texture->GetWidth() != width || result.texture->GetHeight() != height)
		{
			//현재의 텍스쳐는 풀에 던진다(어차피 사용안되면 없어짐)
			//Renderer::TransitionTextureState(result.texture.get(), ResourceState::Undefined);
			Renderer::GetTexturePool()->ReturnAllocation(result);

			//크기에 맞춰서 새로운 텍스쳐를 생성한다.
			Texture2DDesc desc;
			desc.width = width;
			desc.height = height;
			desc.format = RenderFormat::R8G8B8A8_UNORM;
			desc.textureUsage = TextureUsage::RenderTarget | TextureUsage::ShaderResource;
			result.texture = Texture2D::Create(desc);
			result.texture->SetSampler(SamplerDesc::ClampToEdge());

			TextureViewDesc rtvDesc{};
			rtvDesc.type = TextureViewType::RenderTarget;
			rtvDesc.baseMip = 0;
			rtvDesc.mipLevels = 1;
			rtvDesc.baseLayer = 0;
			rtvDesc.layerCount = 1;
			result.renderTargetView = TextureView::Create(result.texture.Get(), rtvDesc);

			//TextureViewDesc srvDesc{};
			//srvDesc.type = TextureViewType::ShaderResource;
			//srvDesc.baseMip = 0;
			//srvDesc.mipLevels = 1;
			//srvDesc.baseLayer = 0;
			//srvDesc.layerCount = 1;
			//result.shaderResourceView = TextureView::Create(result.texture.get(), srvDesc);

			Renderer::TransitionTextureState(result.texture.Get(), ResourceState::RenderTarget);
		}
		else
		{
			Renderer::TransitionTextureState(result.texture.Get(), ResourceState::RenderTarget);
		}

		Renderer::TransitionTextureState(shadowMap.texture.Get(), ResourceState::DepthWrite);
	}
}

