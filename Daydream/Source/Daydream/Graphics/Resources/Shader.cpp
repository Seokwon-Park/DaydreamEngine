#include "DaydreamPCH.h"
#include "Daydream/Graphics/Resources/Shader.h"

#include "Daydream/Graphics/Core/RenderDevice.h"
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

	Shader* ShaderFile::GetStage(ShaderType _type) const
	{
		for (const SharedPtr<Shader>& stage : stages)
		{
			if (stage->GetType() == _type) return stage.Get();
		}
		return nullptr;
	}

	SharedPtr<ShaderFile> ShaderFile::Create(RenderDevice& _device, const ShaderCache& _cache)
	{
		SharedPtr<ShaderFile> file = MakeShared<ShaderFile>();
		for (const ShaderCompileResult& result : _cache.stages)
		{
			SharedPtr<Shader> stage = _device.CreateShader(result.type);
			if (stage == nullptr || !stage->Load(result))
			{
				DAYDREAM_CORE_ERROR("The graphics device can't use the {} of the shader!", GraphicsUtility::GetShaderEntryPointName(result.type));
				return nullptr;
			}
			file->stages.Add(stage);
		}
		return file;
	}
}
