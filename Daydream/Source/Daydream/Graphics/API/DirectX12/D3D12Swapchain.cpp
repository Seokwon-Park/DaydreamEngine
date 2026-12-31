#include "DaydreamPCH.h"
#include "D3D12Swapchain.h"

#include "D3D12Utility.h"

namespace Daydream
{
	D3D12Swapchain::D3D12Swapchain(D3D12RenderDevice* _device, void* _osWindow, const SwapchainDesc& _desc)
		:Swapchain(_desc)
	{
		device = _device;
		desc = _desc;
		bufferCount = _desc.imageCount;
		format = GraphicsUtility::DirectX::ConvertToDXGIFormat(_desc.format);;
		DXGI_SAMPLE_DESC sampleDesc = {};
		sampleDesc.Count = 1;    // 샘플 수 (1이면 MSAA 비활성화)
		sampleDesc.Quality = 0;  // 품질 레벨 (0이면 기본값)

		DXGI_SWAP_CHAIN_DESC1 swapchainDesc;
		ZeroMemory(&swapchainDesc, sizeof(swapchainDesc));
		swapchainDesc.Width = _desc.width;
		swapchainDesc.Height = _desc.height;
		swapchainDesc.Format = format;
		swapchainDesc.Stereo = 0;
		swapchainDesc.SampleDesc = sampleDesc;
		swapchainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		swapchainDesc.BufferCount = _desc.imageCount;
		//swapchainDesc.Scaling = DXGI_SCALING_STRETCH;
		swapchainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		swapchainDesc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
		swapchainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH | DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;

		windowHandle = static_cast<HWND>(_osWindow);

		ComPtr<IDXGISwapChain1> swapChain1;
		HRESULT hr = device->GetFactory()->CreateSwapChainForHwnd(
			device->GetCommandQueue(),
			windowHandle,
			&swapchainDesc,
			nullptr, nullptr,
			swapChain1.GetAddressOf()
		);

		if (SUCCEEDED(hr))
		{
			hr = swapChain1->QueryInterface(swapchain.GetAddressOf());
		}
		if (FAILED(hr))
		{
			DAYDREAM_CORE_ERROR("Failed to create the DirectX12 swapchain! (0x{0:08X})", static_cast<UInt32>(hr));
			return;
		}

		commandLists.Resize(_desc.imageCount);
		for (UInt32 i = 0; i < _desc.imageCount; i++)
		{
			commandLists[i] = MakeShared<D3D12RenderCommandList>(device);
			if (!commandLists[i]->IsValid()) return;
		}

		// 여기서부터 스왑체인이 사용할 백버퍼로 렌더타겟 뷰 생성
		if (!CreateBackBufferView()) return;

		//}

		frameIndex = swapchain->GetCurrentBackBufferIndex();

		fenceValues.Resize(_desc.imageCount);
		fenceEvent.Attach(CreateEventEx(nullptr, nullptr, 0, EVENT_MODIFY_STATE | SYNCHRONIZE));
		if (fenceEvent == nullptr)
		{
			DAYDREAM_CORE_ERROR("Failed to Create FenceEvent!");
			return;
		}
		//fence가 0까지는 완료된 상태로 생성
		hr = device->GetDevice()->CreateFence(fenceValues[frameIndex], D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(fence.GetAddressOf()));
		if (FAILED(hr))
		{
			DAYDREAM_CORE_ERROR("Failed to create the DirectX12 swapchain fence! (0x{0:08X})", static_cast<UInt32>(hr));
			return;
		}
		//fenceValues[frameIndex]++;

		currentFenceValue = 0;
	}
	
	D3D12Swapchain::~D3D12Swapchain()
	{
		if (IsValid())
		{
			WaitForGPU();
		}
		device = nullptr;
	}
	void D3D12Swapchain::SetVSync(bool _enabled)
	{
		desc.isVSync = _enabled; // 다음 Present부터 적용된다
	}

	void D3D12Swapchain::Present()
	{
		const HRESULT hr = swapchain->Present(desc.isVSync, 0);
		if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
		{
			device->ReportLost(GraphicsUtility::DirectX::DescribeResult(device->GetDevice()->GetDeviceRemovedReason()));
		}
		else if (FAILED(hr))
		{
			device->ReportFailure("Could not show the picture in the window: " + GraphicsUtility::DirectX::DescribeResult(hr));
		}
		//frameIndex = 0->1
		frameIndex = swapchain->GetCurrentBackBufferIndex();
	}


	void D3D12Swapchain::BeginFrame()
	{
		if (isSwapchainResized)
		{
			WaitForGPU();

			//이전 백버퍼를 붙잡고 있던 렌더타겟뷰, 텍스쳐배열을 놓아줘야 리사이즈 할 수 있음
			backBufferRTVs.Clear();
			backBufferTextures.Clear();

			const HRESULT hr = swapchain->ResizeBuffers(desc.imageCount, desc.width, desc.height, format, DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH | DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING);
			if (FAILED(hr))
			{
				// 크기는 그대로다. 받을 수 있으면 그것에 계속 그린다
				device->ReportFailure("Could not resize the picture of the window: " + GraphicsUtility::DirectX::DescribeResult(hr));
			}
			if (!CreateBackBufferView())
			{
				device->ReportLost("the picture of the window could not be created");
				return;
			}

			frameIndex = swapchain->GetCurrentBackBufferIndex();
			for (UInt32 i = 0; i < desc.imageCount; i++)
			{
				fenceValues[i] = currentFenceValue;
			}

			isSwapchainResized = false;
		}

		// frameIndex의 작업이 끝난상태인지 확인
		WaitForFence(fenceValues[frameIndex]);

		device->ReclaimDescriptors();

		currentCommandList = commandLists[frameIndex]->GetID3D12GraphicsCommandList();

		commandLists[frameIndex]->Begin();

		ID3D12DescriptorHeap* heaps[] = { device->GetCBVSRVUAVHeap(), device->GetSamplerHeap() };
		currentCommandList->SetDescriptorHeaps(2, heaps);

		D3D12_RESOURCE_BARRIER barr{};
		barr.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barr.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
		barr.Transition.pResource = backBufferTextures[frameIndex]->GetID3D12Resource();
		barr.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
		barr.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
		barr.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
		currentCommandList->ResourceBarrier(1, &barr);
	}

	void D3D12Swapchain::EndFrame()
	{
		D3D12_RESOURCE_BARRIER barr{};

		barr.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barr.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
		barr.Transition.pResource = backBufferTextures[frameIndex]->GetID3D12Resource();
		barr.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
		barr.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
		barr.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
		currentCommandList->ResourceBarrier(1, &barr);

		commandLists[frameIndex]->End();

		Array<ID3D12CommandList*> execCommandLists = { currentCommandList };
		//이제 0번 이미지에 그려
		device->GetCommandQueue()->ExecuteCommandLists((UInt32)execCommandLists.Size(), execCommandLists.Data());

		//여기서 FenceValue = 0 -> 1
		currentFenceValue++;
		//다그리면 Fence에 1 전달해
		device->GetCommandQueue()->Signal(fence.Get(), currentFenceValue);

		//FenceValue[0] = 1; // 이제 0번 이미지 다시 쓰려면 Fence가 1보다 커야된다
		fenceValues[frameIndex] = currentFenceValue;
	}

	//모든 GPU작업이 끝날때까지 대기
	void D3D12Swapchain::WaitForGPU()
	{
		currentFenceValue++;
		//현재 gpu에 있는 작업들 끝나면 currentFenceValue로 fence값 설정해
		device->GetCommandQueue()->Signal(fence.Get(), currentFenceValue);

		//currentFenceValue값 받을때까지 기다려
		WaitForFence(currentFenceValue);
	}

	void D3D12Swapchain::WaitForFence(UInt64 _value)
	{
		// 장치가 멈췄으면 펜스가 가장 큰 값이 되므로 기다리지 않는다
		if (fence->GetCompletedValue() >= _value) return;
		if (SUCCEEDED(fence->SetEventOnCompletion(_value, fenceEvent.Get()))) WaitForSingleObjectEx(fenceEvent.Get(), INFINITE, FALSE);
	}

	bool D3D12Swapchain::CreateBackBufferView()
	{
		TextureDesc textureDesc{};
		textureDesc.width = desc.width;
		textureDesc.height = desc.height;
		textureDesc.mipLevels = 1;
		textureDesc.sampleCount = 1;
		textureDesc.format = desc.format;
		textureDesc.textureUsage = TextureUsage::RenderTarget;
		textureDesc.type = TextureType::Texture2D;

		TextureViewDesc viewDesc;
		viewDesc.format = desc.format;
		viewDesc.type = TextureViewType::RenderTarget;

		backBufferTextures.Resize(desc.imageCount);
		backBufferRTVs.Resize(desc.imageCount);
		for (UInt32 i = 0; i < desc.imageCount; i++)
		{
			ComPtr<ID3D12Resource> backBuffer;
			const HRESULT hr = swapchain->GetBuffer(i, IID_PPV_ARGS(backBuffer.GetAddressOf()));
			if (FAILED(hr))
			{
				device->ReportFailure("Could not get the picture of the window: " + GraphicsUtility::DirectX::DescribeResult(hr));
				return false;
			}
			// 크기를 바꾸지 못했으면 부탁한 크기와 다르다
			const D3D12_RESOURCE_DESC backBufferDesc = backBuffer->GetDesc();
			textureDesc.width = desc.width = static_cast<UInt32>(backBufferDesc.Width);
			textureDesc.height = desc.height = backBufferDesc.Height;
			backBuffer->SetName(L"Swapchain Buffer");
			backBufferTextures[i] = MakeShared<D3D12GPUTexture>(device, textureDesc, backBuffer);
			backBufferTextures[i]->SetState(ResourceState::RenderTarget);
			backBufferRTVs[i] = MakeShared<D3D12TextureView>(device, backBufferTextures[i].Get(), viewDesc);
			if (!backBufferRTVs[i]->IsValid()) return false;
		}
		return true;
	}
}
