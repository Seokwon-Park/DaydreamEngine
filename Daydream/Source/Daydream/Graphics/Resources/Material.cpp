#include "DaydreamPCH.h"
#include "Material.h"

#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"
#include "Daydream/Graphics/Cache/GraphicsCacheRegistry.h"
#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	Material::Material(const ShaderPipeline* _shaderPipeline)
	{
		textureBindingMap = _shaderPipeline->GetMaterialMap();
	}

	Material::~Material()
	{
		textures.Clear();
		//cbuffers.clear();
		//textureCubes.clear();
	}

	void Material::SetTextureBinding(StringID _name, AssetHandle _textureHandle)
	{
		if (textureBindingMap.Find(_name) == textureBindingMap.end())
		{
			//if (!_texture->HasSampler())
			//{
			//	_texture->SetSampler(ResourceManager::GetResource<Sampler>("LinearRepeat"));
			//}
			DAYDREAM_CORE_ERROR("[Material] There is no material Texture. Binding Name : {}", _name.ToString());
			return;
		}
		textures[_name].handle = _textureHandle;
		textures[_name].cache = AssetManager::GetAsset<Texture2D>(textures[_name].handle);
	}

	//void Material::SetTextureCube(const String& _name, SharedPtr<TextureCube> _texture)
	//{
	//	if (materialMap.find(_name) != materialMap.end())
	//	{
	//		textureCubes[_name] = _texture;
	//	}
	//}

	//void Material::SetConstantBuffer(const String& _name, SharedPtr<ConstantBuffer> _constantBuffer)
	//{
	//	if (materialMap.find(_name) != materialMap.end())
	//	{
	//		cbuffers[_name] = _constantBuffer;
	//	}
	//}

	SharedPtr<Material> Material::Create(const GraphicsPipelineState* _pipeline)
	{
		return MakeShared<Material>(_pipeline->GetShaderPipeline());
	}
	SharedPtr<Material> Material::Create(const ShaderPipeline* _shaderPipeline)
	{
		return MakeShared<Material>(_shaderPipeline);
	}
}
