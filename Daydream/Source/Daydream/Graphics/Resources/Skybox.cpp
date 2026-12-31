#include "DaydreamPCH.h"
#include "Skybox.h"

#include "Daydream/Graphics/Core/CommandRecorder.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Utility/MeshGenerator.h"

namespace Daydream
{
	Skybox::Skybox(RenderDevice& _device, const SkyboxAssets& _assets)
		: device(_device)
	{
		skyboxCaptureViewProjection[0].viewMatrix = Matrix4x4::CreateLookToLH(Vector3(0.0f, 0.0f, 0.0f), Vector3(1.0f, 0.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f));
		skyboxCaptureViewProjection[1].viewMatrix = Matrix4x4::CreateLookToLH(Vector3(0.0f, 0.0f, 0.0f), Vector3(-1.0f, 0.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f));
		skyboxCaptureViewProjection[2].viewMatrix = Matrix4x4::CreateLookToLH(Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), Vector3(0.0f, 0.0f, -1.0f));
		skyboxCaptureViewProjection[3].viewMatrix = Matrix4x4::CreateLookToLH(Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, -1.0f, 0.0f), Vector3(0.0f, 0.0f, 1.0f));
		skyboxCaptureViewProjection[4].viewMatrix = Matrix4x4::CreateLookToLH(Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 1.0f), Vector3(0.0f, 1.0f, 0.0f));
		skyboxCaptureViewProjection[5].viewMatrix = Matrix4x4::CreateLookToLH(Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, -1.0f), Vector3(0.0f, 1.0f, 0.0f));

		Matrix4x4 projection = Matrix4x4::CreatePerspectiveLH(Math::DegreeToRadian(90.0f), 1.0f, 0.1f, 10.0f);
		cubeFaceConstantBuffers.Resize(6);
		for (int i = 0; i < 6; i++)
		{
			skyboxCaptureViewProjection[i].projectionMatrix = projection;
			skyboxCaptureViewProjection[i].viewProjectionMatrix = skyboxCaptureViewProjection[i].viewMatrix * skyboxCaptureViewProjection[i].projectionMatrix;
			skyboxCaptureViewProjection[i].viewMatrix.Transpose();
			skyboxCaptureViewProjection[i].projectionMatrix.Transpose();
			skyboxCaptureViewProjection[i].viewProjectionMatrix.Transpose();
			cubeFaceConstantBuffers[i] = ConstantBuffer::Create(device, sizeof(ViewProjectionData));
			if (cubeFaceConstantBuffers[i] == nullptr) return;
		}

		isValid = CreateResources(_assets);
	}

	Skybox::~Skybox()
	{
		//oldTextures.clear();
		//skyboxTextureCube = nullptr;
		equirectangularTexture = nullptr;
		skyboxFaceRTVs.Clear();
		//equirectangularResultTextures.clear();

		/*equirectangularMaterials.clear();
		irradianceMaterials.clear();
		prefilterMaterials.clear();
		resizeMaterial = nullptr;*/
	}

	bool Skybox::CreateResources(const SkyboxAssets& _assets)
	{
		GraphicsPipelineStateDesc desc;
		desc.InitWithShaderPipeline(_assets.equirectangularPipeline);
		desc.renderTargetFormats = { RenderFormat::R16G16B16A16_FLOAT };

		equirectangularPSO = device.RequestPipelineState(desc);

		desc.InitWithShaderPipeline(_assets.irradiancePipeline);
		desc.renderTargetFormats = { RenderFormat::R16G16B16A16_FLOAT };
		irradiancePSO = device.RequestPipelineState(desc);

		desc.InitWithShaderPipeline(_assets.prefilterPipeline);
		desc.renderTargetFormats = { RenderFormat::R16G16B16A16_FLOAT };
		prefilterPSO = device.RequestPipelineState(desc);

		desc.InitWithShaderPipeline(_assets.brdfPipeline);
		desc.renderTargetFormats = { RenderFormat::R16G16B16A16_FLOAT };
		brdfPSO = device.RequestPipelineState(desc);
		if (equirectangularPSO == nullptr || irradiancePSO == nullptr || prefilterPSO == nullptr || brdfPSO == nullptr) return false;

		quadMesh = _assets.quadMesh;
		boxMesh = _assets.boxMesh;

		////////////////////////////////////////////////////////////////////////////Create Default Skybox TextureCubes;
		skyboxMipLevels = (UInt32)std::log2f((Float32)skyboxResolution);

		Texture2DDesc textureDesc{};
		textureDesc.width = skyboxResolution;
		textureDesc.height = skyboxResolution;
		textureDesc.mipLevels = skyboxMipLevels;
		textureDesc.textureUsage = TextureUsage::ShaderResource | TextureUsage::RenderTarget;
		textureDesc.format = RenderFormat::R16G16B16A16_FLOAT;
		skyboxTextureCube = TextureCube::Create(device, textureDesc);
		if (skyboxTextureCube == nullptr) return false;

		TextureViewDesc rtvDesc{};
		TextureViewDesc dsvDesc{};
		skyboxFaceRTVs.Resize(6);
		for (UInt32 i = 0; i < 6; i++)
		{
			rtvDesc.type = TextureViewType::RenderTarget;
			rtvDesc.baseMip = 0;
			rtvDesc.mipLevels = 1;
			rtvDesc.baseLayer = i;
			rtvDesc.layerCount = 1;
			skyboxFaceRTVs[i] = device.CreateTextureView(skyboxTextureCube.Get(), rtvDesc);
			if (skyboxFaceRTVs[i] == nullptr) return false;
		}

		//////////////////////////////////////////////////////////////////////////////////////////////////////////////////

		////////////////////////////////////////////////////////////////////////////Create Irradiance TextureCube

		textureDesc.width = diffuseResolution;
		textureDesc.height = diffuseResolution;
		textureDesc.mipLevels = 1;
		textureDesc.textureUsage = TextureUsage::ShaderResource | TextureUsage::RenderTarget;
		textureDesc.format = RenderFormat::R16G16B16A16_FLOAT;
		irradianceTextureCube = TextureCube::Create(device, textureDesc);
		if (irradianceTextureCube == nullptr) return false;

		irradianceRTVs.Resize(6);
		for (UInt32 i = 0; i < 6; i++)
		{
			rtvDesc.type = TextureViewType::RenderTarget;
			rtvDesc.baseMip = 0;
			rtvDesc.mipLevels = 1;
			rtvDesc.baseLayer = i;
			rtvDesc.layerCount = 1;

			irradianceRTVs[i] = device.CreateTextureView(irradianceTextureCube.Get(), rtvDesc);
			if (irradianceRTVs[i] == nullptr) return false;
		}

		//////////////////////////////////////////////////////////////////////////////////////////////////////////////////

		////////////////////////////////////////////////////////////////////////////Create Prefilter TextureCube

		prefilterMipLevels = (UInt32)std::log2f((Float32)specularResolution);

		textureDesc.width = specularResolution;
		textureDesc.height = specularResolution;
		textureDesc.mipLevels = prefilterMipLevels;
		textureDesc.textureUsage = TextureUsage::ShaderResource | TextureUsage::RenderTarget;
		textureDesc.format = RenderFormat::R16G16B16A16_FLOAT;

		prefilterTextureCube = TextureCube::Create(device, textureDesc);
		if (prefilterTextureCube == nullptr) return false;


		prefilterRTVs.Resize(6 * prefilterMipLevels);
		for (UInt32 mip = 0; mip < prefilterMipLevels; mip++)
		{
			for (UInt32 face = 0; face < 6; face++)
			{
				UInt32 index = prefilterMipLevels * face + mip;


				rtvDesc.type = TextureViewType::RenderTarget;
				rtvDesc.baseMip = mip;
				rtvDesc.mipLevels = 1;
				rtvDesc.baseLayer = face;
				rtvDesc.layerCount = 1;

				prefilterRTVs[index] = device.CreateTextureView(prefilterTextureCube.Get(), rtvDesc);
				if (prefilterRTVs[index] == nullptr) return false;
			}
		}

		roughnessConstantBuffers.Resize(prefilterMipLevels);
		for (UInt32 mip = 0; mip < prefilterMipLevels; mip++)
		{
			roughnessConstantBuffers[mip] = ConstantBuffer::Create(device, sizeof(Vector4));
			if (roughnessConstantBuffers[mip] == nullptr) return false;
		}

		//////////////////////////////////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////////////BRDF

		textureDesc.width = skyboxTextureCube->GetWidth();
		textureDesc.height = skyboxTextureCube->GetHeight();
		textureDesc.mipLevels = 1;
		textureDesc.textureUsage = TextureUsage::ShaderResource | TextureUsage::RenderTarget;
		textureDesc.format = RenderFormat::R16G16B16A16_FLOAT;
		textureDesc.sampler = SamplerDesc::ClampToEdge();
		BRDFTexture = Texture2D::Create(device, textureDesc);
		if (BRDFTexture == nullptr) return false;

		rtvDesc.type = TextureViewType::RenderTarget;
		rtvDesc.baseMip = 0;
		rtvDesc.mipLevels = 1;
		rtvDesc.baseLayer = 0;
		rtvDesc.layerCount = 1;
		BRDFRTV = device.CreateTextureView(BRDFTexture.Get(), rtvDesc);
		if (BRDFRTV == nullptr) return false;

		equirectangularTexture = _assets.defaultPanorama;
		return true;
	}

	void Skybox::Update(CommandRecorder& _recorder, Texture2D* _panorama)
	{
		if (_panorama == nullptr) _panorama = equirectangularTexture;
		if (isGenerated && _panorama == equirectangularTexture) return;

		if (!isGenerated)
		{
			for (int i = 0; i < 6; i++)
			{
				_recorder.UpdateConstantBuffer(cubeFaceConstantBuffers[i].Get(), skyboxCaptureViewProjection[i]);
			}

			// The BRDF table does not depend on the sky, so it is made only once.
			_recorder.TransitionTextureState(BRDFTexture.Get(), ResourceState::RenderTarget);
			GenerateBRDF(_recorder);
			_recorder.TransitionTextureState(BRDFTexture.Get(), ResourceState::ShaderResource);
		}

		equirectangularTexture = _panorama;
		isGenerated = true;
		GenerateEnvironment(_recorder);
	}

	void Skybox::GenerateEnvironment(CommandRecorder& _recorder)
	{
		_recorder.TransitionTextureState(skyboxTextureCube.Get(), ResourceState::RenderTarget);
		GenerateSkyboxCubemap(_recorder);
		_recorder.TransitionTextureState(skyboxTextureCube.Get(), ResourceState::ShaderResource);

		// Both read the sky cubemap.
		_recorder.TransitionTextureState(irradianceTextureCube.Get(), ResourceState::RenderTarget);
		GenerateIrradianceCubemap(_recorder);
		_recorder.TransitionTextureState(irradianceTextureCube.Get(), ResourceState::ShaderResource);

		_recorder.TransitionTextureState(prefilterTextureCube.Get(), ResourceState::RenderTarget);
		GeneratePrefilterCubemap(_recorder);
		_recorder.TransitionTextureState(prefilterTextureCube.Get(), ResourceState::ShaderResource);
	}

	void Skybox::GenerateSkyboxCubemap(CommandRecorder& _recorder)
	{
		for (int i = 0; i < 6; i++)
		{
			RenderingInfo renderingInfo{};

			renderingInfo.renderArea.x = 0;
			renderingInfo.renderArea.y = 0;
			renderingInfo.renderArea.width = skyboxResolution;
			renderingInfo.renderArea.height = skyboxResolution;

			AttachmentDesc attachDesc{};
			attachDesc.view = skyboxFaceRTVs[i].Get();

			renderingInfo.colorAttachments.Add(attachDesc);

			_recorder.BeginRendering(renderingInfo);
			_recorder.BindPipelineState(equirectangularPSO);
			_recorder.BindConstantBuffer("Camera", cubeFaceConstantBuffers[i].Get());
			_recorder.BindShaderResourceView("Texture", equirectangularTexture);
			_recorder.BindMesh(boxMesh);
			_recorder.DrawIndexed(boxMesh->GetIndexCount());
			_recorder.EndRendering(renderingInfo);
		}
		_recorder.GenerateMips(skyboxTextureCube.Get());
	}

	void Skybox::GenerateIrradianceCubemap(CommandRecorder& _recorder)
	{
		for (int i = 0; i < 6; i++)
		{
			RenderingInfo renderingInfo{};

			renderingInfo.renderArea.x = 0;
			renderingInfo.renderArea.y = 0;
			renderingInfo.renderArea.width = diffuseResolution;
			renderingInfo.renderArea.height = diffuseResolution;

			AttachmentDesc attachDesc{};
			attachDesc.view = irradianceRTVs[i].Get();

			renderingInfo.colorAttachments.Add(attachDesc);

			_recorder.BeginRendering(renderingInfo);
			_recorder.BindPipelineState(irradiancePSO);
			_recorder.BindConstantBuffer("Camera", cubeFaceConstantBuffers[i].Get());
			_recorder.BindShaderResourceView("TextureCubemap", skyboxTextureCube.Get());
			_recorder.BindMesh(boxMesh);
			_recorder.DrawIndexed(boxMesh->GetIndexCount());
			_recorder.EndRendering(renderingInfo);
		}
	}

	void Skybox::GeneratePrefilterCubemap(CommandRecorder& _recorder)
	{
		for (UInt32 mip = 0; mip < prefilterMipLevels; mip++)
		{
			roughness = Vector4(0.0f, 0.0f, 0.0f, (float)mip / (prefilterMipLevels - 1));
			_recorder.UpdateConstantBuffer(roughnessConstantBuffers[mip].Get(), roughness);

			RenderArea renderArea;
			renderArea.x = 0;
			renderArea.y = 0;
			renderArea.width = Math::Max(1U, specularResolution >> mip);
			renderArea.height = Math::Max(1U, specularResolution >> mip);

			for (int face = 0; face < 6; face++)
			{
				UInt32 index = prefilterMipLevels * face + mip;

				RenderingInfo renderingInfo{};

				renderingInfo.renderArea = renderArea;

				AttachmentDesc attachDesc{};
				attachDesc.view = prefilterRTVs[index].Get();

				renderingInfo.colorAttachments.Add(attachDesc);

				_recorder.BeginRendering(renderingInfo);
				_recorder.BindPipelineState(prefilterPSO);
				_recorder.BindConstantBuffer("Camera", cubeFaceConstantBuffers[face].Get());
				_recorder.BindConstantBuffer("Roughness", roughnessConstantBuffers[mip].Get());
				_recorder.BindShaderResourceView("TextureCubemap", skyboxTextureCube.Get());
				_recorder.BindMesh(boxMesh);
				_recorder.DrawIndexed(boxMesh->GetIndexCount());
				_recorder.EndRendering(renderingInfo);
			}
		}
	}

	void Skybox::GenerateBRDF(CommandRecorder& _recorder)
	{
		RenderingInfo renderingInfo{};

		renderingInfo.renderArea.x = 0;
		renderingInfo.renderArea.y = 0;
		renderingInfo.renderArea.width = skyboxResolution;
		renderingInfo.renderArea.height = skyboxResolution;

		AttachmentDesc attachDesc{};
		attachDesc.view = BRDFRTV.Get();

		renderingInfo.colorAttachments.Add(attachDesc);
		_recorder.BeginRendering(renderingInfo);
		_recorder.BindPipelineState(brdfPSO);
		_recorder.BindMesh(quadMesh);
		_recorder.DrawIndexed(quadMesh->GetIndexCount());
		_recorder.EndRendering(renderingInfo);
	}
}
