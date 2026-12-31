#pragma once

#include "Daydream/Graphics/Resources/Mesh.h"
#include "Daydream/Graphics/Resources/Texture/Texture2D.h"
#include "Daydream/Graphics/Resources/Texture/TextureCube.h"
#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"
#include "Daydream/Graphics/Core/RenderingInfo.h"
#include "Daydream/Graphics/Resources/Struct/RenderDataStruct.h"

namespace Daydream
{
	class CommandRecorder;
	class RenderDevice;
	class ShaderPipeline;

	// What the sky is made with. They have to outlive the Skybox.
	struct SkyboxAssets
	{
		ShaderPipeline* equirectangularPipeline = nullptr;
		ShaderPipeline* irradiancePipeline = nullptr;
		ShaderPipeline* prefilterPipeline = nullptr;
		ShaderPipeline* brdfPipeline = nullptr;

		Mesh* quadMesh = nullptr;
		Mesh* boxMesh = nullptr;

		Texture2D* defaultPanorama = nullptr;   // Has to be set
	};

	class Skybox
	{
	public:
		Skybox(RenderDevice& _device, const SkyboxAssets& _assets);
		~Skybox();

		// False if a texture, buffer or pipeline of it could not be created. Then it can only be destroyed.
		bool IsValid() const { return isValid; }

		// Makes the sky from a 2:1 panorama texture, together with the light that comes from it. nullptr keeps the last one.
		// Does nothing if it is already the sky, so it can be called every frame.
		// It draws, so call it after the data of the panorama is uploaded and before the scene is drawn.
		void Update(CommandRecorder& _recorder, Texture2D* _panorama);

		inline Texture2D* GetBRDFTexture()
		{
			return BRDFTexture.Get();
		}
		inline TextureCube* GetSkyboxTexture()
		{
			return skyboxTextureCube.Get();
		}
		inline TextureCube* GetIrradianceTexture()
		{
			return irradianceTextureCube.Get();
		}
		inline TextureCube* GetPrefilterTexture()
		{
			return prefilterTextureCube.Get();
		}
	private:
		bool CreateResources(const SkyboxAssets& _assets);
		void GenerateEnvironment(CommandRecorder& _recorder);
		void GenerateSkyboxCubemap(CommandRecorder& _recorder);
		void GenerateIrradianceCubemap(CommandRecorder& _recorder);
		void GeneratePrefilterCubemap(CommandRecorder& _recorder);
		void GenerateBRDF(CommandRecorder& _recorder);

		RenderDevice& device;
		bool isValid = false;

		UInt32 skyboxMipLevels = 0;
		UInt32 prefilterMipLevels = 0;

		Bool isUsingSkybox = true;
		Bool isHDR = false;

		UInt32 skyboxResolution = 512;
		UInt32 diffuseResolution = 64;
		UInt32 specularResolution = 512;

		Vector4 roughness = Vector4(0.0f, 0.0f, 0.0f, 0.0f);

		Matrix4x4 cubeFaceProjMatrix;
		Array<Matrix4x4> captureViewProjections;
		ViewProjectionData skyboxCaptureViewProjection[6];
		Array<UniquePtr<ConstantBuffer>> cubeFaceConstantBuffers;
		Array<UniquePtr<ConstantBuffer>> roughnessConstantBuffers;

		//SharedPtr<Material> equirectangularMaterial;
		//Array<SharedPtr<Material>> equirectangularMaterials;
		//Array<SharedPtr<Material>> irradianceMaterials;
		//Array<SharedPtr<Material>> prefilterMaterials;
		//SharedPtr<Material> resizeMaterial;

		GraphicsPipelineState* equirectangularPSO = nullptr;
		GraphicsPipelineState* irradiancePSO = nullptr;
		GraphicsPipelineState* prefilterPSO = nullptr;
		GraphicsPipelineState* brdfPSO = nullptr;

		Mesh* boxMesh = nullptr;
		Mesh* quadMesh = nullptr;

		SharedPtr<Material> skyboxMaterial;

		Texture2D* equirectangularTexture = nullptr; // 2D->Cube 원본 텍스쳐
		bool isGenerated = false;
		UniquePtr<TextureView> equirectangularSRV; // 2D->Cube 원본 텍스쳐뷰

		Array<UniquePtr<Texture2D>> equirectangularResultTextures;
		Array<UniquePtr<Texture2D>> irradianceResultTextures;
		Array<UniquePtr<Texture2D>> prefilterResultTextures;

		UniquePtr<TextureCube> skyboxTextureCube;
		Array<UniquePtr<TextureView>> skyboxFaceRTVs;

		UniquePtr<TextureCube> irradianceTextureCube;
		UniquePtr<TextureView> irradianceDSV;
		Array<UniquePtr<TextureView>> irradianceRTVs;

		UniquePtr<TextureCube> prefilterTextureCube;
		Array<UniquePtr<TextureView>> prefilterRTVs;

		UniquePtr<Texture2D> BRDFTexture;
		UniquePtr<TextureView> BRDFRTV;
	};
}