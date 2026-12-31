#pragma once

#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"

#include "D3D12RenderDevice.h"

namespace Daydream
{
	class D3D12GraphicsPipelineState : public GraphicsPipelineState
	{
	public:
		// Constrcuter Destructer
		D3D12GraphicsPipelineState(D3D12RenderDevice* _device, GraphicsPipelineStateDesc _desc);
		virtual ~D3D12GraphicsPipelineState();

		bool IsValid() const { return pipeline != nullptr; } // 만들지 못했으면 false

		ID3D12RootSignature* GetID3D12RootSignature() const { return rootSignature.Get(); }
		ID3D12PipelineState* GetID3D12PipelineState() const { return pipeline.Get(); }
		// 셰이더에 없는 이름이면 UINT32_MAX
		UInt32 GetDescriptorTableIndex(StringID _resourceName) const;
		// 텍스처와 함께 쓰는 샘플러의 자리. 셰이더에서 이름이 "텍스처 이름 + Sampler"인 것이다. 없으면 UINT32_MAX
		UInt32 GetSamplerTableIndex(StringID _textureName) const;
	protected:

	private:
		D3D12RenderDevice* device;
		ComPtr<ID3D12RootSignature> rootSignature;
		ComPtr<ID3D12PipelineState> pipeline;

		HashMap<StringID, UInt32> descriptorTable;
		HashMap<StringID, UInt32> samplerTable; // 텍스처 이름으로 찾는다

		Array<D3D12_ROOT_PARAMETER> rootParameters;
		Array<D3D12_DESCRIPTOR_RANGE> srvRanges;
		Array<D3D12_DESCRIPTOR_RANGE> samplerRanges;
	};
}
