#include "DaydreamPCH.h"
#include "RenderGraphPass.h"

namespace Daydream
{
	RenderGraphPass::RenderGraphPass(const String& _name, const RenderPassDesc& _desc)
		: name(_name), desc(_desc)
	{
		CompilePass(_desc.psoDesc.shaderPipeline);
	}

	void RenderGraphPass::CompilePass(ShaderPipeline* _pipeline)
	{
		DAYDREAM_CORE_ASSERT(_pipeline, "[RenderGraph] Pass " + name + " has no shader pipeline");

		pipeline = _pipeline;
		colorWrites.clear();
		colorWrites.resize(pipeline->GetOutputLayoutData().size());
	}

	void RenderGraphPass::AddRead(const RenderGraphRead& _read)
	{
		reads.push_back(_read);
	}

	bool RenderGraphPass::AddColorWrite(const RenderGraphWrite& _write)
	{
		for (UInt32 slot = 0; slot < colorWrites.size(); slot++)
		{
			if (colorWrites[slot].resource == UINT32_MAX)
			{
				return SetColorWrite(slot, _write);
			}
		}

		DAYDREAM_CORE_ERROR("[RenderGraph] Pass {} writes more color targets than its shader outputs ({})", name, colorWrites.size());
		return false;
	}

	bool RenderGraphPass::SetColorWrite(UInt32 _slot, const RenderGraphWrite& _write)
	{
		if (_slot >= colorWrites.size())
		{
			DAYDREAM_CORE_ERROR("[RenderGraph] Pass {} has no color slot {}", name, _slot);
			return false;
		}

		colorWrites[_slot] = _write;
		return true;
	}

	void RenderGraphPass::SetDepthWrite(const RenderGraphWrite& _write)
	{
		depthWrite = _write;
	}
}
