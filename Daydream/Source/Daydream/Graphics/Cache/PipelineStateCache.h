#pragma once

#include "GraphicsResourceCache.h"
#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"

namespace Daydream
{
	class RenderDevice;

	struct GraphicsPipelineStateHash
	{
		UInt64 operator()(const GraphicsPipelineStateDesc& _desc) const;
	};

	class PipelineStateCache : public GraphicsResourceCache<GraphicsPipelineStateDesc, GraphicsPipelineState, GraphicsPipelineStateHash>
	{
	public:
		explicit PipelineStateCache(RenderDevice& _device);
		virtual ~PipelineStateCache();

		virtual UniquePtr<GraphicsPipelineState> CreateResource(const GraphicsPipelineStateDesc& _key) override;

	private:
		RenderDevice& device;
	};
}