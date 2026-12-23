#pragma once

#include "Daydream/Graphics/Resources/Mesh.h"
#include "Daydream/Graphics/Resources/Texture/Texture2D.h"
#include "Daydream/Graphics/Resources/Texture/TextureCube.h"
#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"
#include "Daydream/Graphics/Core/RenderingInfo.h"
#include "Daydream/Graphics/Resources/Struct/RenderDataStruct.h"

namespace Daydream
{
	class Skybox
	{
	public:
		Skybox();
		~Skybox();

		void CreateResources();
		void GenerateDefault();
		void Update();

		// Changes the sky to a 2:1 panorama texture, together with the light that comes from it.
		// Can be called anywhere in a frame. The new sky is made at the start of the next frame.
		// Does nothing if it is already the sky, so it can be called every frame.
		void SetEnvironment(Texture2D* _texture);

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
		void GenerateEnvironment();
		void GenerateSkyboxCubemap();
		void GenerateIrradianceCubemap();
		void GeneratePrefilterCubemap();
		void GenerateBRDF();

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

		//SharedPtr<Framebuffer> captureFramebuffer;
		//SharedPtr<Framebuffer> resizeFramebuffer;
		//SharedPtr<Framebuffer> irradianceFramebuffer;
		//Array<SharedPtr<Framebuffer>> prefilterFramebuffers;

		//SharedPtr<RenderPass> equirectangularRenderPass;
		//SharedPtr<RenderPass> resizeRenderPass;
		//SharedPtr<RenderPass> irradianceRenderPass;

		GraphicsPipelineState* equirectangularPSO = nullptr;
		GraphicsPipelineState* irradiancePSO = nullptr;
		GraphicsPipelineState* prefilterPSO = nullptr;
		GraphicsPipelineState* resizePSO = nullptr;
		GraphicsPipelineState* brdfPSO = nullptr;

		Mesh* boxMesh = nullptr;
		Mesh* quadMesh = nullptr;

		SharedPtr<Material> skyboxMaterial;

		Texture2D* equirectangularTexture = nullptr; // 2D->Cube 원본 텍스쳐
		Texture2D* requestedTexture = nullptr; // the last one given to SetEnvironment
		Texture2D* equirectangularDropTarget; // dummy(No Texture)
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

		UniquePtr<Texture2D> resizeTexture;
		UniquePtr<TextureView> resizeRTV;
	};
}