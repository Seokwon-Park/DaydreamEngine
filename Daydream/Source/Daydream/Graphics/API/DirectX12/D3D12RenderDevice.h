#pragma once

#include "D3D12MemAlloc.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "D3D12HeapAllocator.h"

namespace Daydream
{
	class D3D12RenderDevice : public RenderDevice
	{
	public:
		D3D12RenderDevice();
		virtual ~D3D12RenderDevice();

		virtual void Init() override;
		virtual void Shutdown() override;

		virtual void WaitIdle() override;

		virtual UniquePtr<RenderContext> CreateContext() override;
		virtual SharedPtr<RenderCommandList> CreateRenderCommandList() override;
		virtual UniquePtr<GPUBuffer> CreateGPUBuffer(const BufferDesc& _desc) override;
		virtual UniquePtr<GPUTexture> CreateGPUTexture(const TextureDesc& _desc) override;
		virtual UniquePtr<TextureView> CreateTextureView(Texture* _texture, const TextureViewDesc& _desc) override;
		virtual UniquePtr<GraphicsPipelineState> CreatePipelineState(const GraphicsPipelineStateDesc& _desc)override;
		virtual SharedPtr<Shader> CreateShader(const ShaderType& _type) override;
		virtual UniquePtr<Swapchain> CreateSwapchain(const DaydreamWindow& _window, const SwapchainDesc& _desc)override;
		virtual UniquePtr<Sampler> CreateSampler(const SamplerDesc& _desc) override;
		virtual UniquePtr<ImGuiRenderer> CreateImGuiRenderer() override;
		virtual UniquePtr<GuiRenderer> CreateGuiRenderer() override;

		virtual UInt32 GetAlignedRowPitch(UInt32 _width, RenderFormat _format) const override; 

		ID3D12Device* GetDevice() const { return device.Get(); }
		ID3D12CommandQueue* GetCommandQueue() const { return commandQueue.Get(); }

		D3D12MA::Allocator* GetMemoryAllocator() const { return memoryAllocator.Get(); }
		
		ID3D12DescriptorHeap* GetRTVHeap() const { return rtvHeap.Get(); }
		ID3D12DescriptorHeap* GetDSVHeap() const { return dsvHeap.Get(); }
		ID3D12DescriptorHeap* GetSamplerHeap() const { return samplerHeap.Get(); }
		ID3D12DescriptorHeap* GetCBVSRVUAVHeap() const { return cbvSrvUavHeap.Get(); }

		DescriptorHeapAllocator& GetRTVHeapAlloc() { return rtvHeapAlloc; }
		DescriptorHeapAllocator& GetDSVHeapAlloc() { return dsvHeapAlloc; }
		DescriptorHeapAllocator& GetSamplerHeapAlloc() { return samplerHeapAlloc; }
		DescriptorHeapAllocator& GetCBVSRVUAVHeapAlloc() { return cbvSrvUavHeapAlloc; }
		DescriptorHeapAllocator& GetGuiSRVHeapAlloc() { return guiSrvHeapAlloc; }
		DynamicDescriptorHeapAllocator& GetDynamicSamplerHeapAlloc() { return dynamicSamplerHeapAlloc; }
		DynamicDescriptorHeapAllocator& GetDynamicCBVSRVUAVHeapAlloc() { return dynamicCbvSrvUavHeapAlloc; }
		IDXGIFactory7* GetFactory() const { return dxgiFactory.Get(); }

		// Makes retired descriptors usable again. Call it between frames, when everything recorded so far is submitted.
		void ReclaimDescriptors();


		//void WaitForGPU(IDXGISwapChain3* _swapChain);

	private:

		ComPtr<ID3D12Device> device;
		ComPtr<ID3D12CommandQueue> commandQueue;

		ComPtr<ID3D12RootSignature> rootSignature;
		ComPtr<ID3D12DescriptorHeap> rtvHeap;
		ComPtr<ID3D12DescriptorHeap> dsvHeap;
		ComPtr<ID3D12DescriptorHeap> samplerHeap;
		ComPtr<ID3D12DescriptorHeap> cbvSrvUavHeap;
		ComPtr<ID3D12DescriptorHeap> guiSrvHeap; // 셰이더에서 보이지 않는다. ReverieGUI가 여기서 복사해 간다

		ComPtr<ID3D12DescriptorHeap> dynamicSamplerHeap;
		ComPtr<ID3D12DescriptorHeap> dynamicCbvSrvUavHeap;

		ComPtr<ID3D12PipelineState> pipelineState;
		ComPtr<ID3D12GraphicsCommandList> commandList;

		DescriptorHeapAllocator rtvHeapAlloc;
		DescriptorHeapAllocator dsvHeapAlloc;
		DescriptorHeapAllocator samplerHeapAlloc;
		DescriptorHeapAllocator cbvSrvUavHeapAlloc;
		DescriptorHeapAllocator guiSrvHeapAlloc;

		DynamicDescriptorHeapAllocator dynamicSamplerHeapAlloc;
		DynamicDescriptorHeapAllocator dynamicCbvSrvUavHeapAlloc;

		ComPtr<IDXGIFactory7> dxgiFactory;
		ComPtr<IDXGIAdapter4> dxgiAdapter;
		ComPtr<ID3D12Debug> debugLayer;

		ComPtr<D3D12MA::Allocator> memoryAllocator;

		ComPtr<ID3D12Fence> deviceFence;
		UInt64 deviceFenceValue = 0;
		HANDLE deviceFenceEvent;


	};
}

