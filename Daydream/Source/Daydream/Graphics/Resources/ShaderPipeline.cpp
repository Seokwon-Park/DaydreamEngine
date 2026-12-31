#include "DaydreamPCH.h"
#include "ShaderPipeline.h"


namespace Daydream
{
	const Array<Shader*>& ShaderPipeline::GetShaders() const
	{
		return shaders;
	}

	SharedPtr<ShaderPipeline> ShaderPipeline::Create(const ShaderPipelineDesc& _desc)
	{
		if (_desc.shader == nullptr) return nullptr;   // Loading it wrote the reason to the log
		if (_desc.shader->GetStage(ShaderType::Vertex) == nullptr)
		{
			DAYDREAM_CORE_ERROR("{} has no vertex shader!", _desc.shader->GetAssetName());
			return nullptr;
		}

		SharedPtr<ShaderPipeline> shaderPipeline = MakeShared<ShaderPipeline>(_desc);

		shaderPipeline->SetIOLayoutData();
		shaderPipeline->CreateShaderBindingMap();
		shaderPipeline->CreateMaterialMap();

		return shaderPipeline;
	}

	const ShaderReflectionData* ShaderPipeline::GetShaderBindingInfo(StringID _name) const
	{
		auto itr = shaderBindingMap.Find(_name);

		if (itr == shaderBindingMap.end())
		{
			DAYDREAM_CORE_WARN("{} is not valid ShaderResource Name!", _name.ToString());
			return nullptr;
		}

		return &itr->GetValue();
	}

	ShaderPipeline::ShaderPipeline(const ShaderPipelineDesc& _desc)
	{
		DAYDREAM_CORE_ASSERT(_desc.shader && _desc.shader->GetStage(ShaderType::Vertex), "VS can't be nullptr!");

		for (const SharedPtr<Shader>& stage : _desc.shader->GetStages())
		{
			shaders.Add(stage.Get());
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
		const StringID world = "World";
		bool isGeometry = false;
		for (const Shader* shader : shaders)
		{
			for (const ShaderReflectionData& data : shader->GetShaderReflectionData())
			{
				isGeometry |= data.name == world;
				// Several stages can use the same resource. It has to be bound to all of them.
				auto [itr, isNew] = shaderBindingMap.Add(data.name, data);
				if (!isNew) itr->GetValue().stages |= data.stages;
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
			if (name.ToString().Contains("mat_"))
			{
				materialMap.Add(name, data.shaderResourceType);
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