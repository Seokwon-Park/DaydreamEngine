#pragma once

#include "AssetManager.h"
#include "Daydream/Graphics/Resources/Texture/Texture.h"
#include "Daydream/Graphics/Resources/Model.h"
#include "Daydream/Graphics/Resources/Shader.h"
#include "Daydream/Graphics/Resources/ShaderPipeline.h"


namespace Daydream
{
	class AssetImporter
	{
	public:
		static UniquePtr<Texture2D> LoadTexture2D(const AssetMetadata& _metaData);
		static SharedPtr<Model> LoadModel(const AssetMetadata& _metaData);
		static SharedPtr<ShaderFile> LoadShader(const AssetMetadata& _metaData);
		static SharedPtr<Material> LoadMaterial(const AssetMetadata& _metaData);
	protected:

	private:

	};
}
