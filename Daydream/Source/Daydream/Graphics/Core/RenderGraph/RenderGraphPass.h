#pragma once

#include "RenderGraphTypes.h"
#include "RenderGraphDrawList.h"
#include "RenderGraphBlackboard.h"
#include "RenderGraphResource.h"
#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"

namespace Daydream
{
	struct RenderPassDesc
	{
		// Render target formats can stay empty: the graph knows them from the writes.
		GraphicsPipelineStateDesc psoDesc;
		RenderGraphDrawList drawList;
		// Values only this pass sees, e.g. the skybox's "Camera" without translation.
		RenderGraphBlackboard overrides;
	};

	class RenderGraphPass
	{
	public:
		RenderGraphPass(const String& _name, const RenderPassDesc& _desc);

		// Makes one empty color write slot per pixel shader output.
		void CompilePass(ShaderPipeline* _pipeline);

		void AddRead(const RenderGraphRead& _read);
		// Fills the first empty slot. Returns false if the shader has no output left.
		bool AddColorWrite(const RenderGraphWrite& _write);
		bool SetColorWrite(UInt32 _slot, const RenderGraphWrite& _write);
		void SetDepthWrite(const RenderGraphWrite& _write);
		void SetPipelineState(const GraphicsPipelineState* _pipelineState) { pipelineState = _pipelineState; }

		const String& GetName() const { return name; }
		const RenderPassDesc& GetDesc() const { return desc; }
		const ShaderPipeline* GetPipeline() const { return pipeline; }
		// nullptr until the graph is compiled.
		const GraphicsPipelineState* GetPipelineState() const { return pipelineState; }
		const Array<RenderGraphRead>& GetReads() const { return reads; }
		const Array<RenderGraphWrite>& GetColorWrites() const { return colorWrites; }
		const RenderGraphWrite& GetDepthWrite() const { return depthWrite; }

	private:
		String name;
		RenderPassDesc desc;
		ShaderPipeline* pipeline = nullptr;
		const GraphicsPipelineState* pipelineState = nullptr;

		// A slot or depthWrite with resource == UINT32_MAX is not connected.
		Array<RenderGraphRead> reads;
		Array<RenderGraphWrite> colorWrites;
		RenderGraphWrite depthWrite;
	};
}
