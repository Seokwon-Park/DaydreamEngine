#include "DaydreamPCH.h"
#include "D3D12GraphicsPipelineState.h"

#include "D3D12Utility.h"
#include "D3D12Shader.h"

namespace Daydream
{
	D3D12GraphicsPipelineState::D3D12GraphicsPipelineState(D3D12RenderDevice* _device, GraphicsPipelineStateDesc _desc)
		:GraphicsPipelineState(_desc)
	{
		device = _device;

		Array<D3D12_INPUT_ELEMENT_DESC> inputLayoutDesc;

		for (const auto& info : shaderPipeline->GetInputLayoutData())
		{
			D3D12_INPUT_ELEMENT_DESC elementDesc;
			elementDesc.SemanticName = info.name.CStr();
			elementDesc.SemanticIndex = info.location;
			elementDesc.Format = GraphicsUtility::DirectX::ConvertToDXGIFormat(info.format);
			elementDesc.InputSlot = 0;
			elementDesc.AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;
			elementDesc.InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;
			elementDesc.InstanceDataStepRate = 0;

			inputLayoutDesc.Add(elementDesc);
		}

		UInt64 resourceSize = shaderPipeline->GetShaderBindingMap().Size();
		srvRanges.Reserve(resourceSize);
		samplerRanges.Reserve(resourceSize);
		
		UInt32 index = 0;
		for (const auto& [name, data] : shaderPipeline->GetShaderBindingMap())
		{
			switch (data.shaderResourceType)
			{
			case ShaderReflectionDataType::ConstantBuffer:
			{
				D3D12_ROOT_PARAMETER rootParam = {};
				rootParam.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
				rootParam.Descriptor.ShaderRegister = data.binding;
				rootParam.Descriptor.RegisterSpace = data.set;
				rootParam.ShaderVisibility = GraphicsUtility::DirectX12::GetD3D12ShaderVisibility(data.stages);
				rootParameters.Add(rootParam);				
				break;
			}

			case ShaderReflectionDataType::StructuredBuffer:
			{
				D3D12_ROOT_PARAMETER rootParam = {};
				rootParam.ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
				rootParam.Descriptor.ShaderRegister = data.binding;
				rootParam.Descriptor.RegisterSpace = data.set;
				rootParam.ShaderVisibility = GraphicsUtility::DirectX12::GetD3D12ShaderVisibility(data.stages);
				rootParameters.Add(rootParam);
				break;
			}

			case ShaderReflectionDataType::Texture:
			{
				D3D12_DESCRIPTOR_RANGE srvRange{};
				srvRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
				srvRange.NumDescriptors = 1;
				srvRange.BaseShaderRegister = data.binding;
				srvRange.RegisterSpace = data.set;
				srvRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
				srvRanges.Add(srvRange);

				D3D12_ROOT_PARAMETER rootParam{};
				rootParam.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
				rootParam.DescriptorTable.NumDescriptorRanges = 1;
				rootParam.DescriptorTable.pDescriptorRanges = &srvRanges.Last();
				rootParam.ShaderVisibility = GraphicsUtility::DirectX12::GetD3D12ShaderVisibility(data.stages);
				rootParameters.Add(rootParam);
				break;
			}
			case ShaderReflectionDataType::Sampler:
			{
				D3D12_DESCRIPTOR_RANGE samplerRange{};
				samplerRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER;
				samplerRange.NumDescriptors = 1;
				samplerRange.BaseShaderRegister = data.binding;
				samplerRange.RegisterSpace = data.set;
				samplerRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
				samplerRanges.Add(samplerRange);

				D3D12_ROOT_PARAMETER rootParam = {};
				rootParam.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
				rootParam.DescriptorTable.NumDescriptorRanges = 1;
				rootParam.DescriptorTable.pDescriptorRanges = &samplerRanges[samplerRanges.Size() - 1];
				rootParam.ShaderVisibility = GraphicsUtility::DirectX12::GetD3D12ShaderVisibility(data.stages);
				rootParameters.Add(rootParam);
				break;
			}
			default:
				break;
			}
			descriptorTable[name] = Cast<UInt32>(rootParameters.Size()-1);
		}

		// 그릴 때마다 이름을 만들지 않도록 텍스처마다 샘플러를 미리 찾아 둔다
		Array<StringID> texturesWithoutSampler;
		for (const auto& [name, data] : shaderPipeline->GetShaderBindingMap())
		{
			if (data.shaderResourceType != ShaderReflectionDataType::Texture) continue;

			auto itr = descriptorTable.Find(name.ToString() + "Sampler");
			if (itr != descriptorTable.end()) samplerTable.Add(name, itr->GetValue());
			else texturesWithoutSampler.Add(name);
		}
		// Load로만 읽는 텍스처는 샘플러가 없는 것이 맞다. 짝이 없는 샘플러가 남았을 때만 이름이 틀린 것이다
		if (samplerTable.Size() < samplerRanges.Size())
		{
			for (const StringID name : texturesWithoutSampler)
			{
				DAYDREAM_CORE_WARN("Texture {0} has no sampler. It must be named {0}Sampler", name.ToString());
			}
		}

		D3D12_ROOT_DESCRIPTOR rootDescriptor;
		rootDescriptor.ShaderRegister = 0;    // HLSL의 b0 레지스터
		rootDescriptor.RegisterSpace = 0;     // 기본 레지스터 공간


		//// 2. 루트 파라미터(Root Parameter) 정의
		//D3D12_ROOT_PARAMETER rootParameters[2];
		//rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV; // 루트 CBV 타입
		//rootParameters[0].Descriptor = rootDescriptor;
		//rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX; // 예: 정점 셰이더에서만 사용
		//		
		//rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		//rootParameters[1].DescriptorTable.NumDescriptorRanges = 1;
		//rootParameters[1].DescriptorTable.pDescriptorRanges = &range;
		//rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

		//D3D12_STATIC_SAMPLER_DESC staticSamplers[1] = {};
		//staticSamplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
		//staticSamplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
		//staticSamplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
		//staticSamplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
		//staticSamplers[0].MipLODBias = 0;
		//staticSamplers[0].MaxAnisotropy = 0;
		//staticSamplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
		//staticSamplers[0].BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
		//staticSamplers[0].MinLOD = 0;
		//staticSamplers[0].MaxLOD = D3D12_FLOAT32_MAX;
		//staticSamplers[0].ShaderRegister = 0;  // s0
		//staticSamplers[0].RegisterSpace = 0;
		//staticSamplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

		D3D12_ROOT_SIGNATURE_DESC rootSignatureDesc{};
		rootSignatureDesc.NumParameters = (UINT)rootParameters.Size();
		rootSignatureDesc.pParameters = rootParameters.Data();
		rootSignatureDesc.NumStaticSamplers = 0;
		rootSignatureDesc.pStaticSamplers = nullptr;
		rootSignatureDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

		ComPtr<ID3DBlob> signature;
		ComPtr<ID3DBlob> error;
		HRESULT hr = D3D12SerializeRootSignature(&rootSignatureDesc, D3D_ROOT_SIGNATURE_VERSION_1, &signature, &error);
		DAYDREAM_CORE_ASSERT(SUCCEEDED(hr), "Failed to serialize root signature");

		hr = _device->GetDevice()->CreateRootSignature(0, signature->GetBufferPointer(), signature->GetBufferSize(), IID_PPV_ARGS(rootSignature.GetAddressOf()));
		DAYDREAM_CORE_ASSERT(SUCCEEDED(hr), "Failed to create root signature");

		/*D3D12_RASTERIZER_DESC rasterizerDesc{};
		rasterizerDesc.FillMode = D3D12_FILL_MODE_SOLID;
		rasterizerDesc.CullMode = D3D12_CULL_MODE_BACK;
		rasterizerDesc.FrontCounterClockwise = false;
		rasterizerDesc.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
		rasterizerDesc.DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP;
		rasterizerDesc.SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS;
		rasterizerDesc.DepthClipEnable = TRUE;
		rasterizerDesc.MultisampleEnable = FALSE;
		rasterizerDesc.AntialiasedLineEnable = FALSE;
		rasterizerDesc.ForcedSampleCount = 0;
		rasterizerDesc.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;*/

		D3D12_RASTERIZER_DESC rasterizerDesc = GraphicsUtility::DirectX12::ConvertToD3D12RasterizerDesc(_desc.rasterizerState);

		DXGI_SAMPLE_DESC sampleDesc{};
		sampleDesc.Count = _desc.sampleCount;
		sampleDesc.Quality = 0;

		/*auto rpDesc = _desc.renderPass->GetDesc();*/
		
		D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineStateDesc{};
		pipelineStateDesc.pRootSignature = rootSignature.Get();
		pipelineStateDesc.VS = Cast<D3D12Shader*>(shaderPipeline->GetShader(ShaderType::Vertex))->GetShaderBytecode();
		Shader* pixelShader = shaderPipeline->GetShader(ShaderType::Pixel);
		if (pixelShader)
		{
			// PS가 있으면 바이트코드 설정
			pipelineStateDesc.PS = Cast<D3D12Shader*>(pixelShader)->GetShaderBytecode();
		}
		else
		{
			// PS가 없으면 (Depth Only 등) { nullptr, 0 } 으로 설정
			pipelineStateDesc.PS = { nullptr, 0 };
		}
		//desc.PS = static_cast<D3D12Shader*>(shaderGroup->GetShader(ShaderType::Pixel).get())->GetShaderBytecode();
		pipelineStateDesc.RasterizerState = rasterizerDesc;
		pipelineStateDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		pipelineStateDesc.NumRenderTargets = (UInt32)desc.renderTargetFormats.Size();
		pipelineStateDesc.SampleDesc = sampleDesc;
		pipelineStateDesc.InputLayout.NumElements = static_cast<UInt32>(inputLayoutDesc.Size());
		pipelineStateDesc.InputLayout.pInputElementDescs = inputLayoutDesc.Data();
		for (UInt32 i = 0; i < desc.renderTargetFormats.Size(); i++)
		{
			pipelineStateDesc.RTVFormats[i] = GraphicsUtility::DirectX::ConvertToDXGIFormat(desc.renderTargetFormats[i]);
		}
		pipelineStateDesc.DSVFormat = GraphicsUtility::DirectX::ConvertToDSVFormat(desc.depthStencilFormat);
		pipelineStateDesc.SampleMask = UINT_MAX;

		pipelineStateDesc.BlendState.AlphaToCoverageEnable = FALSE;
		pipelineStateDesc.BlendState.IndependentBlendEnable = FALSE;
		const D3D12_RENDER_TARGET_BLEND_DESC defaultRenderTargetBlendDesc = {
			FALSE,FALSE,
			D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
			D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
			D3D12_LOGIC_OP_NOOP,
			D3D12_COLOR_WRITE_ENABLE_ALL,
		};
		for (UINT i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
			pipelineStateDesc.BlendState.RenderTarget[i] = defaultRenderTargetBlendDesc;

		pipelineStateDesc.DepthStencilState = GraphicsUtility::DirectX12::ConvertToD3D12DepthStencilDesc(_desc.depthStencilState);

		hr = device->GetDevice()->CreateGraphicsPipelineState(&pipelineStateDesc, IID_PPV_ARGS(pipeline.GetAddressOf()));
		if (FAILED(hr))
		{
			// 에러 코드 출력
			DAYDREAM_CORE_ERROR("PSO creation failed with HRESULT: 0x{:x}", hr);
		}
		DAYDREAM_CORE_ASSERT(SUCCEEDED(hr), "Failed to create pipeline!");
	}

	D3D12GraphicsPipelineState::~D3D12GraphicsPipelineState()
	{
	}

	UInt32 D3D12GraphicsPipelineState::GetDescriptorTableIndex(StringID _resourceName) const
	{
		auto itr = descriptorTable.Find(_resourceName);
		return itr != descriptorTable.end() ? itr->GetValue() : UINT32_MAX;
	}

	UInt32 D3D12GraphicsPipelineState::GetSamplerTableIndex(StringID _textureName) const
	{
		auto itr = samplerTable.Find(_textureName);
		return itr != samplerTable.end() ? itr->GetValue() : UINT32_MAX;
	}
	//SharedPtr<Material> D3D12PipelineState::CreateMaterial()
	//{
	//	return MakeShared<D3D12Material>(device, this);
	//}
}

