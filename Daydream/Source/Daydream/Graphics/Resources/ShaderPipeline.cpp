#include "DaydreamPCH.h"
#include "ShaderPipeline.h"

#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	const Array<Shader*>& ShaderPipeline::GetShaders() const
	{
		return shaders;
	}

	Shared<ShaderPipeline> ShaderPipeline::Create(const ShaderPipelineDesc& _desc)
	{
		Shared<ShaderPipeline> shaderPipeline = MakeShared<ShaderPipeline>(_desc);

		shaderPipeline->SetIOLayoutData();
		shaderPipeline->CreateShaderBindingMap();
		shaderPipeline->CreateMaterialMap();

		return shaderPipeline;
	}

	const ShaderReflectionData* ShaderPipeline::GetShaderBindingInfo(const String& _name) const
	{
		auto itr = shaderBindingMap.find(_name);

		if (itr == shaderBindingMap.end())
		{
			DAYDREAM_CORE_WARN("{} is not valid ShaderResource Name!", _name);
			return nullptr;
		}

		return &itr->second;
	}

	ShaderPipeline::ShaderPipeline(const ShaderPipelineDesc& _desc)
	{
		DAYDREAM_CORE_ASSERT(_desc.shader && _desc.shader->GetStage(ShaderType::Vertex), "VS can't be nullptr!");

		for (const Shared<Shader>& stage : _desc.shader->GetStages())
		{
			shaders.push_back(stage.get());
		}

		rasterizerState = _desc.rasterizerState;
		depthStencilState = _desc.depthStencilState;
		blendState = _desc.blendState;
	}

	void ShaderPipeline::SetIOLayoutData()
	{
		const Shader* pixelShader = GetShader(ShaderType::Pixel);
		pipelineInputData = GetShader(ShaderType::Vertex)->GetShaderInputData();
		if (pixelShader != nullptr) pipelineOutputData = pixelShader->GetShaderOutputData();
	}

	void ShaderPipeline::CreateShaderBindingMap()
	{
		bool isGeometry = false;
		for (const Shader* shader : shaders)
		{
			for (const ShaderReflectionData& data : shader->GetShaderReflectionData())
			{
				isGeometry |= data.name == "World";
				// Several stages can use the same resource. It has to be bound to all of them.
				auto [itr, isNew] = shaderBindingMap.insert({ data.name, data });
				if (!isNew) itr->second.stages |= data.stages;
				setCount = Math::Max(setCount, data.set + 1);
			}
		}
		
		if (isGeometry)
		{
			pipelineType = PipelineType::Geometry;
		}
	}

	void ShaderPipeline::CreateMaterialMap()
	{
		for (const auto& [name, data] : shaderBindingMap)
		{
			if (data.name.find("mat_") != String::npos)
			{
				materialMap.insert({ data.name,data.shaderResourceType });
			}
		}
	}


	Shader* ShaderPipeline::GetShader(ShaderType _type) const
	{
		for (Shader* shader : shaders)
		{
			if (shader->GetType() == _type) return shader;
		}
		return nullptr;
	}
}