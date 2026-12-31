#pragma once

#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"
#include "D3D11RenderDevice.h"

namespace Daydream
{
	class D3D11GraphicsPipelineState : public GraphicsPipelineState
	{
	public:
		D3D11GraphicsPipelineState(D3D11RenderDevice* _device, GraphicsPipelineStateDesc _desc);

		bool IsValid() const { return blend != nullptr; } // 만들지 못했으면 false. 생성자가 마지막으로 만드는 것

		void BindPipelineState() const;
		//virtual SharedPtr<Material> CreateMaterial() override;
	private:
		D3D11RenderDevice* device;

		ID3D11VertexShader* vertexShader = nullptr;
		ID3D11PixelShader* pixelShader = nullptr;
		ID3D11GeometryShader* geometryShader = nullptr;
		ID3D11HullShader* hullShader = nullptr;
		ID3D11DomainShader* domainShader = nullptr;

		ComPtr<ID3D11RasterizerState> rasterizer;
		ComPtr<ID3D11DepthStencilState> depthStencil;
		ComPtr<ID3D11BlendState> blend;
		ComPtr<ID3D11InputLayout> inputLayout;

	};
}
