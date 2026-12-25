#include "DaydreamPCH.h"
#include "PipelineStateCache.h"

#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"

#include "Daydream/Graphics/Core/RenderDevice.h"
#include "DescHasher.h"

namespace Daydream
{
	namespace
	{
		// Each function lists every member, so adding one to the desc breaks the build here.
		void AddToHash(DescHasher& _hasher, const RasterizerStateDesc& _desc)
		{
			const auto& [fillMode, cullMode, frontCounterClockwise, depthClipEnable, scissorEnable,
				multisampleEnable, antialiasedLineEnable, depthBias, depthBiasClamp, slopeScaledDepthBias] = _desc;
			_hasher.Add(fillMode, cullMode, frontCounterClockwise, depthClipEnable, scissorEnable);
			_hasher.Add(multisampleEnable, antialiasedLineEnable, depthBias, depthBiasClamp, slopeScaledDepthBias);
		}

		void AddToHash(DescHasher& _hasher, const StencilOperationDesc& _desc)
		{
			const auto& [failOp, depthFailOp, passOp, compareFunc] = _desc;
			_hasher.Add(failOp, depthFailOp, passOp, compareFunc);
		}

		void AddToHash(DescHasher& _hasher, const DepthStencilStateDesc& _desc)
		{
			const auto& [depthEnable, depthWriteEnable, depthFunc, stencilEnable, stencilReadMask,
				stencilWriteMask, frontFace, backFace] = _desc;
			_hasher.Add(depthEnable, depthWriteEnable, depthFunc, stencilEnable, stencilReadMask, stencilWriteMask);
			AddToHash(_hasher, frontFace);
			AddToHash(_hasher, backFace);
		}

		void AddToHash(DescHasher& _hasher, const BlendStateDesc& _desc)
		{
			const auto& [temp] = _desc;
			_hasher.Add(temp);
		}
	}

	PipelineStateCache::PipelineStateCache(RenderDevice& _device)
		: device(_device)
	{
	}

	PipelineStateCache::~PipelineStateCache()
	{
		
	}

	UniquePtr<GraphicsPipelineState> PipelineStateCache::CreateResource(const GraphicsPipelineStateDesc& _key)
	{
		return device.CreatePipelineState(_key);
	}


	UInt64 GraphicsPipelineStateHash::operator()(const GraphicsPipelineStateDesc& _desc) const
	{
		const auto& [shaderPipeline, rasterizerState, depthStencilState, blendState,
			renderTargetFormats, depthStencilFormat, sampleCount] = _desc;

		DescHasher hasher;
		hasher.Add(shaderPipeline, depthStencilFormat, sampleCount);
		AddToHash(hasher, rasterizerState);
		AddToHash(hasher, depthStencilState);
		AddToHash(hasher, blendState);
		for (RenderFormat format : renderTargetFormats)
		{
			hasher.Add(format);
		}
		return hasher.GetHash();
	}
}
