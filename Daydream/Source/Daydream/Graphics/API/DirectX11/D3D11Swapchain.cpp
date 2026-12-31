#include "DaydreamPCH.h"
#include "D3D11Swapchain.h"

#include "D3D11Utility.h"

namespace Daydream
{

	D3D11Swapchain::D3D11Swapchain(D3D11RenderDevice* _device, void* _osWindow, const SwapchainDesc& _desc)
		:Swapchain(_desc)
	{
		device = _device;
		DAYDREAM_CORE_ASSERT(device, "Device is nullptr");

		DXGI_SAMPLE_DESC sampleDesc = {};
		sampleDesc.Count = 1;    // 샘플 수 (1이면 MSAA 비활성화)
		sampleDesc.Quality = 0;  // 품질 레벨 (0이면 기본값)

		DXGI_MODE_DESC bufferDesc{}; // 주사율과 배율은 0으로 두어 DXGI가 고르게 한다
		bufferDesc.Width = _desc.width;
		bufferDesc.Height = _desc.height;
		//bufferDesc.RefreshRate 
		//bufferDesc.Scaling = DXGI_MODE_SCALING_STRETCHED;
		//bufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED; // 프로그레시브로 설정
		bufferDesc.Format = GraphicsUtility::DirectX::ConvertToDXGIFormat(_desc.format);

		DXGI_SWAP_CHAIN_DESC swapchainDesc;
		swapchainDesc.BufferDesc = bufferDesc;
		swapchainDesc.SampleDesc = sampleDesc;
		swapchainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		swapchainDesc.BufferCount = _desc.imageCount;
		swapchainDesc.OutputWindow = static_cast<HWND>(_osWindow);
		swapchainDesc.Windowed = true;
		swapchainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		swapchainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

		HRESULT hr = device->GetFactory()->CreateSwapChain(device->GetDevice(), &swapchainDesc, swapchain.GetAddressOf());
		if (FAILED(hr))
		{
			DAYDREAM_CORE_ERROR("Failed to create the DirectX11 swapchain! (0x{0:08X})", static_cast<UInt32>(hr));
			return;
		}

		CreateBackBufferView();
	}

	D3D11Swapchain::~D3D11Swapchain()
	{
		device = nullptr;
	}
	void D3D11Swapchain::SetVSync(bool _enabled)
	{
		desc.isVSync = _enabled; // 다음 Present부터 적용된다
	}
	void D3D11Swapchain::Present()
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
	}

	//}

	void D3D11Swapchain::BeginFrame()
	{
		if (isSwapchainResized)
		{
			//이전 백버퍼를 붙잡고 있던 렌더타겟뷰, 텍스쳐배열을 놓아줘야 리사이즈 할 수 있음
			backBufferRTV = nullptr;
			backBufferTexture = nullptr;

			const HRESULT hr = swapchain->ResizeBuffers(0, desc.width, desc.height, GraphicsUtility::DirectX::ConvertToDXGIFormat(desc.format), 0);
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
			isSwapchainResized = false;
		}

		//}
	}

	void D3D11Swapchain::EndFrame()
	{
		//device->GetContext()->OMSetRenderTargets(0, nullptr, nullptr);
	}

	bool D3D11Swapchain::CreateBackBufferView()
	{
		ComPtr<ID3D11Texture2D> backBuffer;
		const HRESULT hr = swapchain->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
		if (FAILED(hr))
		{
			device->ReportFailure("Could not get the picture of the window: " + GraphicsUtility::DirectX::DescribeResult(hr));
			return false;
		}

		// 크기를 바꾸지 못했으면 부탁한 크기와 다르다
		D3D11_TEXTURE2D_DESC backBufferDesc{};
		backBuffer->GetDesc(&backBufferDesc);
		desc.width = backBufferDesc.Width;
		desc.height = backBufferDesc.Height;

		TextureDesc textureDesc{};
		textureDesc.width = desc.width;
		textureDesc.height = desc.height;
		textureDesc.mipLevels = 1;
		textureDesc.sampleCount = 1;
		textureDesc.format = desc.format;
		textureDesc.textureUsage = TextureUsage::RenderTarget;
		textureDesc.type = TextureType::Texture2D;

		backBufferTexture = MakeShared<D3D11GPUTexture>(device, textureDesc, backBuffer);

		TextureViewDesc viewDesc;
		viewDesc.format = desc.format;
		viewDesc.type = TextureViewType::RenderTarget;

		backBufferRTV = MakeShared<D3D11TextureView>(device, backBufferTexture.Get(), viewDesc);
		if (!backBufferRTV->IsValid()) backBufferRTV = nullptr;
		return backBufferRTV != nullptr;
	}

}