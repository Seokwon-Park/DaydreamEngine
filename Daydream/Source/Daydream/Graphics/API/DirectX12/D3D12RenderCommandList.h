#pragma once

#include "Daydream/Graphics/Core/RenderCommandList.h"
#include "D3D12RenderDevice.h"

namespace Daydream
{
	class D3D12RenderCommandList : public RenderCommandList
	{
	public:
		D3D12RenderCommandList(D3D12RenderDevice* _device);
		~D3D12RenderCommandList();

		bool IsValid() const { return commandList != nullptr; } // 만들지 못했으면 false

		virtual void Begin() override;
		virtual void End() override;
		virtual void WaitForCompletion() override;

		ID3D12GraphicsCommandList* GetID3D12GraphicsCommandList() const { return commandList.Get(); }
		ID3D12CommandAllocator* GetID3D12Allocator() const { return commandAllocator.Get(); }
	protected:

	private:
		D3D12RenderDevice* device;

		ComPtr<ID3D12GraphicsCommandList> commandList;
		ComPtr<ID3D12CommandAllocator> commandAllocator;

		ComPtr<ID3D12Fence> singleTimeFence;
		UInt64 uploadFenceValue;
		HANDLE uploadFenceEvent;
	};
}
