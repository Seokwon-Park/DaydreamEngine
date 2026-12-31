#pragma once

#include "D3D12RenderDevice.h"
#include "D3D12Texture.h"
#include "Daydream/Graphics/Resources/Texture/TextureView.h"

namespace Daydream
{
	class D3D12TextureView : public TextureView
	{
	public:
		explicit D3D12TextureView(D3D12RenderDevice* _device, D3D12GPUTexture* _texture,const TextureViewDesc& _desc);
		virtual ~D3D12TextureView();

		bool IsValid() const { return cpuHandle.ptr != 0 && (guiHeapAlloc == nullptr || guiHandle.ptr != 0); } // 만들지 못했으면 false

		// A copy would return the same descriptor twice.
		D3D12TextureView(const D3D12TextureView&) = delete;
		D3D12TextureView& operator=(const D3D12TextureView&) = delete;

		virtual UInt64 GetGuiTextureId() const override { return guiHandle.ptr; }

		void SetCPUHandle(D3D12_CPU_DESCRIPTOR_HANDLE _cpuHandle) { cpuHandle = _cpuHandle; }
		void SetGPUHandle(D3D12_GPU_DESCRIPTOR_HANDLE _gpuHandle) { gpuHandle = _gpuHandle; }

		D3D12_CPU_DESCRIPTOR_HANDLE GetCPUHandle() const { return cpuHandle; }
		D3D12_GPU_DESCRIPTOR_HANDLE GetGPUHandle() const { return gpuHandle; }

	private:
		DescriptorHeapAllocator* heapAlloc = nullptr; // the heap of the descriptor
		D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle = {};
		D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = {};

		DescriptorHeapAllocator* guiHeapAlloc = nullptr;
		D3D12_CPU_DESCRIPTOR_HANDLE guiHandle = {}; // ReverieGUI가 자기 힙으로 복사해 갈 SRV
	};
}
