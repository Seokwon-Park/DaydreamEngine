#include "DaydreamPCH.h"
#include "SceneRenderer.h"

#include "CommandRecorder.h"
#include "FrameResources.h"
#include "RenderDevice.h"
#include "UploadQueue.h"
#include "Daydream/Graphics/Resources/Skybox.h"
#include "Daydream/Scene/Components/TransformComponent.h"
#include "Daydream/Scene/Components/LightComponents.h"
#include "Daydream/Scene/Components/MeshRendererComponent.h"
#include "Daydream/Scene/Components/SkyComponent.h"
#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	SceneRenderer::SceneRenderer(RenderDevice& _device, FrameResources& _frameResources, AssetManager& _assetManager)
		: device(_device), frameResources(_frameResources), assetManager(_assetManager)
	{
		renderGraph = MakeUnique<RenderGraph>(device, frameResources, assetManager.GetAsset<Mesh>(AssetDefaults::QuadMeshHandle));
		renderGraphPreview = MakeUnique<RenderGraphPreview>(device, frameResources, RenderGraphPreviewAssets
			{
				.previewPipeline = assetManager.GetAsset<ShaderPipeline>(AssetDefaults::TexturePreviewPipelineHandle),
				.rangePipeline = assetManager.GetAsset<ShaderPipeline>(AssetDefaults::TextureRangePipelineHandle),
				.quadMesh = assetManager.GetAsset<Mesh>(AssetDefaults::QuadMeshHandle),
			});
		renderGraph->SetPreview(renderGraphPreview.Get());
		skyboxMesh = assetManager.GetAsset<Mesh>(AssetDefaults::SkyboxSphereHandle);
		// Without the picture of the sky a white one takes its place. A sky without a picture gives no light, so it doesn't show.
		Texture2D* panorama = assetManager.GetAsset<Texture2D>(AssetDefaults::SkyPanoramaHandle);
		if (panorama == nullptr) panorama = assetManager.GetAsset<Texture2D>(AssetDefaults::AlbedoHandle);
		skybox = MakeUnique<Skybox>(device, SkyboxAssets
			{
				.equirectangularPipeline = assetManager.GetAsset<ShaderPipeline>(AssetDefaults::EquirectangularPipelineHandle),
				.irradiancePipeline = assetManager.GetAsset<ShaderPipeline>(AssetDefaults::IrradiancePipelineHandle),
				.prefilterPipeline = assetManager.GetAsset<ShaderPipeline>(AssetDefaults::PrefilterPipelineHandle),
				.brdfPipeline = assetManager.GetAsset<ShaderPipeline>(AssetDefaults::BRDFPipelineHandle),
				.quadMesh = assetManager.GetAsset<Mesh>(AssetDefaults::QuadMeshHandle),
				.boxMesh = assetManager.GetAsset<Mesh>(AssetDefaults::BoxMeshHandle),
				.defaultPanorama = panorama,
			});

		if (!skybox->IsValid()) return;

		result = CreateResultTexture(1, 1);
		if (result.texture == nullptr) return;

		//TextureViewDesc srvDesc{};
		//srvDesc.type = TextureViewType::ShaderResource;
		//srvDesc.baseMip = 0;
		//srvDesc.mipLevels = 1;
		//srvDesc.baseLayer = 0;
		//srvDesc.layerCount = 1;
		//result.shaderResourceView = TextureView::Create(result.texture.get(), srvDesc);

		Texture2DDesc desc;
		desc.width = 2048;
		desc.height = 2048;
		desc.format = RenderFormat::R24G8_TYPELESS;
		desc.textureUsage = TextureUsage::DepthStencil | TextureUsage::ShaderResource;
		desc.sampler = SamplerDesc::ClampToEdge();
		shadowMap.texture = Texture2D::Create(device, desc);
		if (shadowMap.texture == nullptr) return;

		TextureViewDesc dsvDesc{};
		dsvDesc.type = TextureViewType::DepthStencil;
		dsvDesc.baseMip = 0;
		dsvDesc.mipLevels = 1;
		dsvDesc.baseLayer = 0;
		dsvDesc.layerCount = 1;
		shadowMap.depthStencilView = device.CreateTextureView(shadowMap.texture.Get(), dsvDesc);
		if (shadowMap.depthStencilView == nullptr) return;
		isValid = true;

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
		frameResources.GetTextures().ReturnAllocation(result);
		frameResources.GetTextures().ReturnAllocation(shadowMap);
	}

	void SceneRenderer::RenderScene(CommandRecorder& _recorder, const SceneData& _sceneData)
	{
		drawWidth = Math::Max(1U, _sceneData.width);
		drawHeight = Math::Max(1U, _sceneData.height);
		GrowResultTexture(drawWidth, drawHeight);
		// 더 큰 텍스처를 만들지 못했으면 쓰던 크기로 그린다. 뷰포트에는 늘어나 보인다
		drawWidth = Math::Min(drawWidth, result.texture->GetWidth());
		drawHeight = Math::Min(drawHeight, result.texture->GetHeight());

		// G버퍼도 결과와 같은 크기로 만들고 같은 만큼만 그린다
		const UInt32 width = result.texture->GetWidth();
		const UInt32 height = result.texture->GetHeight();

		const Scene* scene = _sceneData.scene;
		CameraData cameraData = _sceneData.cameraData;
		cameraData.viewProj.viewMatrix.Transpose();
		cameraData.viewProj.projectionMatrix.Transpose();
		cameraData.viewProj.viewProjectionMatrix.Transpose();

		Texture2D* panorama = FindPanorama(scene);
		PrepareLighting(scene, cameraData);

		RenderGraphDrawList opaqueDrawList = CreateDrawListFromScene(_sceneData.scene, cameraData);

		// 위에서 처음 불러온 메시와 텍스처도 이번 프레임에 쓰므로, 그리기 전에 데이터를 올린다
		device.GetUploadQueue().RecordPending(_recorder);
		skybox->Update(_recorder, panorama);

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

		RenderGraphResourceHandle positionHandle = renderGraph->AddResource("PositionTexture", { RenderFormat::R16G16B16A16_FLOAT, width, height, drawWidth, drawHeight });
		RenderGraphResourceHandle albedoHandle = renderGraph->AddResource("AlbedoTexture", { RenderFormat::R8G8B8A8_UNORM, width, height, drawWidth, drawHeight });
		RenderGraphResourceHandle normalHandle = renderGraph->AddResource("NormalTexture", { RenderFormat::R16G16B16A16_FLOAT, width, height, drawWidth, drawHeight });
		RenderGraphResourceHandle rmaoHandle = renderGraph->AddResource("RMAOTexture", { RenderFormat::R8G8B8A8_UNORM, width, height, drawWidth, drawHeight });
		RenderGraphResourceHandle gbufferDepthHandle = renderGraph->AddResource("GBufferDepth", { RenderFormat::R24G8_TYPELESS, width, height, drawWidth, drawHeight });
		RenderGraphResourceHandle shadowDepthHandle = renderGraph->AddExternalWriteResource("DepthTexture", shadowMap);
		RenderGraphResourceHandle resultHandle = renderGraph->AddExternalWriteResource("Result", result, drawWidth, drawHeight);

		// Shadow
		RenderPassDesc shadowPassDesc{};
		shadowPassDesc.psoDesc.InitWithShaderPipeline(assetManager.GetAsset<ShaderPipeline>(AssetDefaults::DepthPipelineHandle));
		shadowPassDesc.drawList = opaqueDrawList;
		RenderGraphPassHandle shadowPass = renderGraph->AddRenderPass("ShadowPass", shadowPassDesc);
		renderGraph->WriteDepthStencil(shadowPass, shadowDepthHandle);

		// GBuffer
		RenderPassDesc gBufferPassDesc{};
		gBufferPassDesc.psoDesc.InitWithShaderPipeline(assetManager.GetAsset<ShaderPipeline>(AssetDefaults::GBufferPipelineHandle));
		gBufferPassDesc.drawList = opaqueDrawList;
		RenderGraphPassHandle gBufferPass = renderGraph->AddRenderPass("GBufferPass", gBufferPassDesc);
		renderGraph->Write(gBufferPass, positionHandle);
		renderGraph->Write(gBufferPass, normalHandle);
		renderGraph->Write(gBufferPass, albedoHandle);
		renderGraph->Write(gBufferPass, rmaoHandle);
		renderGraph->WriteDepthStencil(gBufferPass, gbufferDepthHandle);

		// Deferred lighting
		RenderPassDesc lightingPassDesc{};
		lightingPassDesc.psoDesc.InitWithShaderPipeline(assetManager.GetAsset<ShaderPipeline>(AssetDefaults::DeferredPBRPipelineHandle));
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
			skyboxPassDesc.psoDesc.InitWithShaderPipeline(assetManager.GetAsset<ShaderPipeline>(AssetDefaults::EnvironmentPipelineHandle));
			skyboxPassDesc.drawList.AddDrawObject(skyboxMesh);
			skyboxPassDesc.overrides.SetConstant("Camera", skyboxViewProjection);
			skyboxPassDesc.overrides.SetConstant("Sky", Vector4(lightData.skyIntensity, 0.0f, 0.0f, 0.0f));
			RenderGraphPassHandle skyboxPass = renderGraph->AddRenderPass("SkyboxPass", skyboxPassDesc);
			renderGraph->Write(skyboxPass, resultHandle, AttachmentLoadOp::Load);
			renderGraph->WriteDepthStencil(skyboxPass, gbufferDepthHandle, AttachmentLoadOp::Load);
		}

		// Grid. Blends over everything above, and the scene's depth hides what is behind objects.
		if (_sceneData.isGridVisible)
		{
			RenderPassDesc gridPassDesc{};
			gridPassDesc.psoDesc.InitWithShaderPipeline(assetManager.GetAsset<ShaderPipeline>(AssetDefaults::GridPipelineHandle));
			RenderGraphPassHandle gridPass = renderGraph->AddRenderPass("GridPass", gridPassDesc);
			renderGraph->Write(gridPass, resultHandle, AttachmentLoadOp::Load);
			renderGraph->WriteDepthStencil(gridPass, gbufferDepthHandle, AttachmentLoadOp::Load);
		}

		// World axes. Added after the grid, so they cover its lines.
		if (_sceneData.isAxisVisible)
		{
			RenderPassDesc axisPassDesc{};
			axisPassDesc.psoDesc.InitWithShaderPipeline(assetManager.GetAsset<ShaderPipeline>(AssetDefaults::AxisPipelineHandle));
			RenderGraphPassHandle axisPass = renderGraph->AddRenderPass("AxisPass", axisPassDesc);
			renderGraph->Write(axisPass, resultHandle, AttachmentLoadOp::Load);
			renderGraph->WriteDepthStencil(axisPass, gbufferDepthHandle, AttachmentLoadOp::Load);
		}

		renderGraph->Compile();
		renderGraph->Execute(_recorder);

		// The editor shows both as images.
		_recorder.TransitionTextureState(result.texture.Get(), ResourceState::ShaderResource);
		_recorder.TransitionTextureState(shadowMap.texture.Get(), ResourceState::ShaderResource);
	}
	 
	RenderGraphDrawList SceneRenderer::CreateDrawListFromScene(const Scene* _scene, const CameraData& _cameraData)
	{
		RenderGraphDrawList drawList{};

		Vector3 cameraPos = _cameraData.transform.position;
		_scene->store.ForEach<MeshRendererComponent, WorldTransformComponent>([&](Entity, const MeshRendererComponent& _renderer, const WorldTransformComponent& _world)
			{
				Mesh* mesh = assetManager.GetAsset<Mesh>(_renderer.mesh);
				Material* material = assetManager.GetAsset<Material>(_renderer.material);
				if (mesh == nullptr || material == nullptr) return;

				drawList.AddDrawObject(mesh, material, _world.matrix, Vector3::Distance(cameraPos, _world.GetPosition()));
			});
		return drawList;
	}

	Texture2D* SceneRenderer::FindPanorama(const Scene* _scene)
	{
		const SkyComponent* sky = nullptr;
		UInt32 skyIndex = 0;
		_scene->store.ForEach<SkyComponent>([&](Entity _entity, const SkyComponent& _sky)
			{
				if (sky != nullptr && skyIndex < _entity.GetIndex()) return;

				sky = &_sky;
				skyIndex = _entity.GetIndex();
			});

		Texture2D* panorama = sky ? assetManager.GetAsset<Texture2D>(sky->panorama) : nullptr;
		lightData.skyIntensity = panorama ? sky->intensity : 0.0f;
		return panorama;
	}

	void SceneRenderer::PrepareLighting(const Scene* _scene, const CameraData& _cameraData)
	{
		directionalLights.Clear();
		pointLights.Clear();
		spotLights.Clear();
		lightData.eyePos = _cameraData.transform.position;

		Entity shadowLight;
		UInt64 shadowLightPosition = 0;
		_scene->store.ForEach<DirectionalLightComponent, WorldTransformComponent>([&](Entity _entity, const DirectionalLightComponent& _light, const WorldTransformComponent& _world)
			{
				if (shadowLight.IsNull() || _entity.GetIndex() < shadowLight.GetIndex())
				{
					shadowLight = _entity;
					shadowLightPosition = directionalLights.Size();
				}
				directionalLights.Add({ .direction = _world.GetForward(), .intensity = _light.intensity, .color = _light.color });
			});

		_scene->store.ForEach<PointLightComponent, WorldTransformComponent>([&](Entity, const PointLightComponent& _light, const WorldTransformComponent& _world)
			{
				pointLights.Add({ .position = _world.GetPosition(), .range = _light.range, .color = _light.color, .intensity = _light.intensity });
			});

		_scene->store.ForEach<SpotLightComponent, WorldTransformComponent>([&](Entity, const SpotLightComponent& _light, const WorldTransformComponent& _world)
			{
				spotLights.Add({
					.position = _world.GetPosition(),
					.range = _light.range,
					.direction = _world.GetForward(),
					.intensity = _light.intensity,
					.color = _light.color,
					.innerConeCos = Math::CosDegree(_light.innerAngle),
					.outerConeCos = Math::CosDegree(_light.outerAngle) });
			});

		if (!shadowLight.IsNull())
		{
			// The shader uses the shadow map for the first directional light.
			Swap(directionalLights[0], directionalLights[shadowLightPosition]);

			const WorldTransformComponent& world = *_scene->store.Find<WorldTransformComponent>(shadowLight);
			lightViewProj.viewMatrix = Matrix4x4::CreateLookToLH(-world.GetForward() * 10.0f, world.GetForward(), world.GetUp());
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

	Texture2DAllocation SceneRenderer::CreateResultTexture(UInt32 _width, UInt32 _height) const
	{
		Texture2DDesc desc;
		desc.width = _width;
		desc.height = _height;
		desc.format = RenderFormat::R8G8B8A8_UNORM;
		desc.textureUsage = TextureUsage::RenderTarget | TextureUsage::ShaderResource;
		desc.sampler = SamplerDesc::ClampToEdge();

		Texture2DAllocation created;
		created.texture = Texture2D::Create(device, desc);
		if (created.texture == nullptr) return {};

		TextureViewDesc rtvDesc{};
		rtvDesc.type = TextureViewType::RenderTarget;
		rtvDesc.baseMip = 0;
		rtvDesc.mipLevels = 1;
		rtvDesc.baseLayer = 0;
		rtvDesc.layerCount = 1;
		created.renderTargetView = device.CreateTextureView(created.texture.Get(), rtvDesc);
		if (created.renderTargetView == nullptr) return {};
		return created;
	}

	void SceneRenderer::GrowResultTexture(UInt32 _width, UInt32 _height)
	{
		const UInt32 oldWidth = result.texture->GetWidth();
		const UInt32 oldHeight = result.texture->GetHeight();
		if (_width > oldWidth || _height > oldHeight)
		{
			// 패널을 끌어 키우는 동안 매 프레임 만들지 않도록 넉넉하게 잡는다
			constexpr UInt32 GrowStep = 128;
			const auto grow = [](UInt32 _old, UInt32 _new) { return _new > _old ? (_new + GrowStep - 1) / GrowStep * GrowStep : _old; };

			Texture2DAllocation grown = CreateResultTexture(grow(oldWidth, _width), grow(oldHeight, _height));
			if (grown.texture == nullptr) return;

			// 쓰던 텍스처는 풀에 돌려주면 GPU가 다 쓴 뒤에 지워진다
			frameResources.GetTextures().ReturnAllocation(result);
			result = Move(grown);
		}
	}
}
