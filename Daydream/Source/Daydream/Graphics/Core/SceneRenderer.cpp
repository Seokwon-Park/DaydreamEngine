#include "DaydreamPCH.h"
#include "SceneRenderer.h"

#include "Renderer.h"
#include "Daydream/Scene/Components/TransformComponent.h"
#include "Daydream/Scene/Components/LightComponent.h"
#include "Daydream/Scene/Components/MeshRendererComponent.h"
#include "Daydream/Scene/Components/SkyComponent.h"
#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	namespace
	{
		// 셰이더가 받는 개수를 넘으면 넣지 않고 false
		template<typename T, UInt32 Capacity>
		bool AddLight(T (&_lights)[Capacity], UInt32& _count, const T& _light)
		{
			if (_count == Capacity) return false;

			_lights[_count++] = _light;
			return true;
		}
	}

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
		for (EntityHandle entityHandle : _scene->GetAllEntities())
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
		lightData.skyIntensity = 0.0f;
		for (EntityHandle handle : _scene->GetAllEntities())
		{
			GameEntity* entity = _scene->GetEntity(handle);
			SkyComponent* sky = entity ? entity->GetComponent<SkyComponent>() : nullptr;
			if (sky == nullptr) continue;

			if (Texture2D* panorama = AssetManager::GetAsset<Texture2D>(sky->GetPanorama()))
			{
				Renderer::GetSkybox()->SetEnvironment(panorama);
				lightData.skyIntensity = sky->GetIntensity();
			}
			return;
		}
	}

	void SceneRenderer::PrepareLighting(Scene* _scene, const CameraData& _cameraData)
	{
		lightData.dirLightCount = 0;
		lightData.pointLightCount = 0;
		lightData.spotLightCount = 0;
		lightData.eyePos = _cameraData.transform.position;
		bool isEveryLightAdded = true;
		for (EntityHandle handle : _scene->GetAllEntities())
		{
			GameEntity* entity = _scene->GetEntity(handle);
			if (!entity) continue;

			LightComponent* lightComponent = entity->GetComponent<LightComponent>();
			Transform transform = entity->GetComponent<TransformComponent>()->GetTransform();

			//TODO : Fix Later
			if (mainLightComponent == nullptr && lightComponent)
			{
				mainLightComponent = lightComponent;
			}

			if (lightComponent == mainLightComponent)
			{
				lightViewProj.viewMatrix = Matrix4x4::CreateLookToLH(-transform.GetForward() * 10.0f, transform.GetForward(), transform.GetUp());
				lightViewProj.projectionMatrix = Matrix4x4::CreateOrthographicLH(-20.0f, 20.0f, -20.0f, 20.0f, -200.0f, 200.0f);
				lightViewProj.viewProjectionMatrix = lightViewProj.viewMatrix * lightViewProj.projectionMatrix;
				lightViewProj.viewMatrix.Transpose();
				lightViewProj.projectionMatrix.Transpose();
				lightViewProj.viewProjectionMatrix.Transpose();
			}

			if (lightComponent != nullptr)
			{
				Light light = lightComponent->GetLight();
				switch (light.type)
				{
				case Directional:
				{
					DirectionalLight dirLight;
					dirLight.color = light.color;
					dirLight.direction = transform.GetForward();
					dirLight.intensity = light.intensity;
					isEveryLightAdded &= AddLight(lightData.dirLights, lightData.dirLightCount, dirLight);
					break;
				}
				case Point:
				{
					PointLight pointLight;
					pointLight.color = light.color;
					pointLight.range = light.range;
					pointLight.intensity = light.intensity;
					pointLight.position = transform.position;
					isEveryLightAdded &= AddLight(lightData.pointLights, lightData.pointLightCount, pointLight);
					break;
				}
				case Spot:
				{
					SpotLight spotLight;
					spotLight.position = transform.position;
					spotLight.range = light.range;
					spotLight.direction = transform.GetForward();
					spotLight.intensity = light.intensity;
					spotLight.color = light.color;
					spotLight.innerConeCos = Math::CosDegree(light.spotInnerAngle);
					spotLight.outerConeCos = Math::CosDegree(light.spotOuterAngle);
					isEveryLightAdded &= AddLight(lightData.spotLights, lightData.spotLightCount, spotLight);
					break;
				}
				}
			}
		}

		if (!isEveryLightAdded && !hasTooManyLights)
		{
			DAYDREAM_CORE_WARN("Too many lights. Only the first {} directional, {} point and {} spot lights are drawn.",
				std::size(lightData.dirLights), std::size(lightData.pointLights), std::size(lightData.spotLights));
		}
		hasTooManyLights = !isEveryLightAdded;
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

