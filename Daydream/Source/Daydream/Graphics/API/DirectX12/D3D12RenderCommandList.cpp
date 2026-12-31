#include "DaydreamPCH.h"
#include "D3D12RenderCommandList.h"

#include "D3D12Utility.h"

namespace Daydream
{
	D3D12RenderCommandList::D3D12RenderCommandList(D3D12RenderDevice* _device)
	{
		device = _device;

		HRESULT hr = device->GetDevice()->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(commandAllocator.GetAddressOf()));
		if (SUCCEEDED(hr)) hr = device->GetDevice()->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, commandAllocator.Get(), nullptr, IID_PPV_ARGS(commandList.GetAddressOf()));
		if (FAILED(hr))
		{
			device->ReportFailure("Could not create a command list: " + GraphicsUtility::DirectX::DescribeResult(hr));
			return;
		}

		commandList->Close();
	}

	D3D12RenderCommandList::~D3D12RenderCommandList()
	{
	}
	void D3D12RenderCommandList::Begin()
	{
		HRESULT result = commandAllocator->Reset();
		result = commandList->Reset(commandAllocator.Get(), nullptr);
	}
	void D3D12RenderCommandList::End()
	{
		commandList->Close();
	}
	void D3D12RenderCommandList::WaitForCompletion()
	{

	}
}

