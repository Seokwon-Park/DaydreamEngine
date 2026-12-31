#pragma once

#include "Daydream/Graphics/Core/Swapchain.h"
#include "D3D12RenderDevice.h"
#include "D3D12TextureView.h"
#include "D3D12RenderCommandList.h"


namespace Daydream
{
	class D3D12Swapchain : public Swapchain
	{
	public:
		D3D12Swapchain(D3D12RenderDevice* _device, void* _osWindow, const SwapchainDesc& _desc);
		virtual ~D3D12Swapchain() override;

		bool IsValid() const { return fence != nullptr; } // 생성자가 마지막으로 만드는 것

		virtual void SetVSync(bool _enabled) override;
		virtual void Present() override;
		//virtual void ResizeSwapchain(UInt32 _width, UInt32 height) override;

		virtual void BeginFrame() override;
		virtual void EndFrame() override;

		virtual TextureView* GetCurrentRenderTargetView() const { return backBufferRTVs[frameIndex].Get(); };
		virtual GPUTexture* GetCurrentTexture() const override { return backBufferTextures[frameIndex].Get(); }
		virtual RenderCommandList* GetCurrentCommandList() const { return commandLists[frameIndex].Get(); };

		void WaitForGPU();

		UInt32 GetBackbufferIndex() { return frameIndex; }

		inline IDXGISwapChain3* GetDXGISwapchain() { return swapchain.Get(); }
	private:
		bool CreateBackBufferView();
		void WaitForFence(UInt64 _value);

		D3D12RenderDevice* device;
		ComPtr<IDXGISwapChain3> swapchain;
		Array<SharedPtr<D3D12RenderCommandList>> commandLists;
		ID3D12GraphicsCommandList* currentCommandList;
		//Array<ComPtr<ID3D12GraphicsCommandList>> commandLists;
		//Array<ComPtr<ID3D12CommandAllocator>> commandAllocators;

		Array<SharedPtr<D3D12GPUTexture>> backBufferTextures;
		Array<SharedPtr<D3D12TextureView>> backBufferRTVs;

		Int32 frameIndex = 0;
		UInt32 bufferCount = 0;
		UInt64 currentFenceValue = 0;
		DXGI_FORMAT format;

		Array<ComPtr<ID3D12Resource>> d3d12Backbuffers;

		ComPtr<ID3D12Fence> fence;
		Array<UInt64> fenceValues;
		Wrappers::Event fenceEvent;

		HWND windowHandle;
	};
}