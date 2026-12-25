#pragma once

#include "AssetManager.h"
#include "Daydream/Graphics/Resources/Texture/Texture.h"
#include "Daydream/Graphics/Resources/Model.h"
#include "Daydream/Graphics/Resources/Shader.h"
#include "Daydream/Graphics/Resources/ShaderPipeline.h"


namespace Daydream
{
	class ShaderCompileHelper;

	// Models and materials refer to other assets, so loading one can register and load more.
	class AssetImporter
	{
	public:
		static UniquePtr<Texture2D> LoadTexture2D(const AssetMetadata& _metaData);
		static SharedPtr<Model> LoadModel(const AssetMetadata& _metaData, AssetManager& _assetManager);
		static SharedPtr<ShaderFile> LoadShader(const AssetMetadata& _metaData, ShaderCompileHelper& _shaderCompiler);
		static SharedPtr<Material> LoadMaterial(const AssetMetadata& _metaData, AssetManager& _assetManager);
	protected:

	private:

	};
}
