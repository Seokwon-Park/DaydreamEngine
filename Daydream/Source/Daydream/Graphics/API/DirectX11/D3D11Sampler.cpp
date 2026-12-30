#include "DaydreamPCH.h"
#include "D3D11Sampler.h"

#include "D3D11Utility.h"

namespace Daydream
{
	D3D11Sampler::D3D11Sampler(D3D11RenderDevice* _device, const SamplerDesc& _desc)
	{
		device = _device;

		D3D11_SAMPLER_DESC desc = GraphicsUtility::DirectX11::ConvertToD3D11SamplerDesc(_desc);
		const HRESULT hr = device->GetDevice()->CreateSamplerState(&desc, sampler.GetAddressOf());
		if (FAILED(hr)) device->ReportFailure("Could not create a sampler: " + GraphicsUtility::DirectX::DescribeResult(hr));
	}
}
