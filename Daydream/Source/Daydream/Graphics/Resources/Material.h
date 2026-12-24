#pragma once

#include "Daydream/Graphics/Resources/Shader.h"

namespace Daydream
{
	class ShaderPipeline;
	class Sampler;
	class GraphicsPipelineState;
	class Texture2D;

	struct TextureBinding
	{
		AssetHandle handle = AssetHandle();
		Texture2D* cache = nullptr;
	};

	struct MaterialData
	{
		String name;

		// 텍스처 파일 경로들
		String albedoMapPath = "";
		//String specularTexturePath;
		String normalMapPath = "";
		// ... PBR 텍스처 경로들 (metallic, roughness, ao ...)
		String metallicMapPath = "";
		String roughnessMapPath = "";
		String AOMapPath = "";

		// 텍스처가 아닌 상수 값들
		Vector3 diffuseColor = { 0.8f, 0.8f, 0.8f };
		float shininess = 32.0f;
		// ... PBR 상수 값들 (metallicFactor, roughnessFactor ...)
	};

	class Material : public Asset
	{
	public:
		ASSET_CLASS_TYPE(Material)
		Material() = default;
		Material(const ShaderPipeline* _shaderGroup);
		~Material();

		void SetTextureBinding(StringID _name, AssetHandle _textureHandle);
		//void SetTextureCube(const String& _name, SharedPtr<TextureCube> _textureCube);
		//void SetConstantBuffer(const String& _name, SharedPtr<ConstantBuffer> _constantBuffer);

		inline const HashMap<StringID, TextureBinding>& GetTextureBindings() const { return textures; }
		//inline const HashMap<String, SharedPtr<TextureCube>>& GetAllTextureCube() { return textureCubes; }
		//inline const HashMap<String, SharedPtr<ConstantBuffer>>& GetAllConstantBuffer() { return cbuffers; }

		static SharedPtr<Material> Create(const GraphicsPipelineState* _pipeline);
		static SharedPtr<Material> Create(const ShaderPipeline* _shaderPipeline);

	protected:
		bool isOverrideRS = false;
		bool isOverrideDSS = false;
		bool isOverrideBS = false;

		HashMap<StringID, ShaderReflectionDataType> textureBindingMap;
		HashMap<StringID, TextureBinding> textures;

	private:
	};
}