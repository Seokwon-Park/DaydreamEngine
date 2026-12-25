#include "DaydreamPCH.h"
#include "GraphicsPipelineState.h"

namespace Daydream
{
	GraphicsPipelineState::GraphicsPipelineState(const GraphicsPipelineStateDesc& _desc)
	{
		desc = _desc;
		shaderPipeline = _desc.shaderPipeline;
	}
}
