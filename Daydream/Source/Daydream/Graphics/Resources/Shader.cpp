#include "DaydreamPCH.h"
#include "Daydream/Graphics/Resources/Shader.h"

#include "Daydream/Core/Application.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Graphics/Utility/ShaderCompileHelper.h"

namespace Daydream
{
	bool Shader::LoadCache(const Path& _cachePath)
	{
		FileReader reader(_cachePath);

		if (!reader.IsOpened()) return false;

		ShaderCompileResult result;
		if (!result.Load(reader)) return false;

		// Compares the content, not the file times: git sets those to the time of the checkout.
		for (const ShaderSourceFile& source : result.sources)
		{
			if (ShaderCompileHelper::HashSource(source.path) != source.hash) return false;
		}

		result.input.swap(input);
		result.output.swap(output);
		result.reflection.swap(reflection);

		for (auto& data : reflection)
		{
			data.shaderType = shaderType;
		}
		return CreateNativeShader(result.bytecode);
	}

	Shared<Shader> Shader::Create(const ShaderType& _type)
	{
		return Renderer::GetRenderDevice()->CreateShader(_type);
	}
}
