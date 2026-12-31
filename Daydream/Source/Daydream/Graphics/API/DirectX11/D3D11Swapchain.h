#pragma once

#include "Daydream/Graphics/Core/Swapchain.h"
#include "D3D11RenderDevice.h"
#include "D3D11TextureView.h"

namespace Daydream
{
	class D3D11Swapchain : public Swapchain
	{
	public:
		D3D11Swapchain(D3D11RenderDevice* _device, void* _osWindow, const SwapchainDesc& _desc);
		virtual ~D3D11Swapchain();

		bool IsValid() const { return backBufferRTV != nullptr; } // 생성자가 마지막으로 만드는 것

		virtual void SetVSync(bool _enabled) override;
		virtual void Present() override;
		//virtual void ResizeSwapchain(UInt32 _width, UInt32 _height) override;

		virtual void BeginFrame() override;
		virtual void EndFrame() override;

		virtual TextureView* GetCurrentRenderTargetView() const { return backBufferRTV.Get(); };
		virtual GPUTexture* GetCurrentTexture() const override { return backBufferTexture.Get(); }
		virtual RenderCommandList* GetCurrentCommandList() const { return nullptr; };

		inline IDXGISwapChain* GetDXGISwapchain() { return swapchain.Get(); }

	private:
		bool CreateBackBufferView();

		D3D11RenderDevice* device;
		ComPtr<IDXGISwapChain> swapchain;

		SharedPtr<D3D11GPUTexture> backBufferTexture;
		SharedPtr<D3D11TextureView> backBufferRTV;
	};
}