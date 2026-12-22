#pragma once

#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"

namespace Daydream
{
	namespace BuiltIn
	{
		namespace PSO
		{
			const GraphicsPipelineState* Depth();
			const GraphicsPipelineState* GBuffer();
			const GraphicsPipelineState* Deferred();
			const GraphicsPipelineState* EnvironmentCubemap();
		}
	}
}
