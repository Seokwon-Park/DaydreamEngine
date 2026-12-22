#include "DaydreamPCH.h"
#include "Daydream/Graphics/Resources/Shader.h"

#include "Daydream/Core/Application.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Graphics/Utility/GraphicsUtility.h"

namespace Daydream
{
	bool Shader::Load(const ShaderCompileResult& _result)
	{
		input = _result.input;
		output = _result.output;
		reflection = _result.reflection;

		for (auto& data : reflection)
		{
			data.stages = GraphicsUtility::ConvertToShaderStage(shaderType);
		}
		return CreateNativeShader(_result.bytecode);
	}

	SharedPtr<Shader> Shader::Create(const ShaderType& _type)
	{
		return Renderer::GetRenderDevice()->CreateShader(_type);
	}

	Shader* ShaderFile::GetStage(ShaderType _type) const
	{
		for (const SharedPtr<Shader>& stage : stages)
		{
			if (stage->GetType() == _type) return stage.Get();
		}
		return nullptr;
	}

	SharedPtr<ShaderFile> ShaderFile::Create(const ShaderCache& _cache)
	{
		SharedPtr<ShaderFile> file = MakeShared<ShaderFile>();
		for (const ShaderCompileResult& result : _cache.stages)
		{
			SharedPtr<Shader> stage = Shader::Create(result.type);
			if (stage == nullptr || !stage->Load(result)) return nullptr;
			file->stages.Add(stage);
		}
		return file;
	}
}
