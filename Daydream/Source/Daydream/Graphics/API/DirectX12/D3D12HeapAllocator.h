#pragma once

namespace Daydream
{
	// 메인 스레드가 할당하고 렌더 스레드가 되돌려 주므로 잠그고 쓴다
	class DescriptorHeapAllocator
	{
	public:
		void Create(ID3D12Device* _device, ID3D12DescriptorHeap* _heap)
		{
			DAYDREAM_CORE_ASSERT(heap == nullptr && freeIndices.IsEmpty(), "Can't Create Heap Allocator");
			heap = _heap;
			D3D12_DESCRIPTOR_HEAP_DESC desc = heap->GetDesc();
			heapType = desc.Type;
			heapStartCpu = heap->GetCPUDescriptorHandleForHeapStart();
			if (heapType != D3D12_DESCRIPTOR_HEAP_TYPE_RTV &&
				heapType != D3D12_DESCRIPTOR_HEAP_TYPE_DSV)
			{
				heapStartGpu = heap->GetGPUDescriptorHandleForHeapStart();
			}
			else
			{
				heapStartGpu.ptr = 0;
			}
			heapHandleIncrement = _device->GetDescriptorHandleIncrementSize(heapType);
			freeIndices.Reserve((int)desc.NumDescriptors);
			numDescriptors = desc.NumDescriptors;
			for (int n = desc.NumDescriptors; n > 0; n--)
				freeIndices.Add(n - 1);
		}
		void Destroy()
		{
			heap = nullptr;
			freeIndices.Clear();
			retiredDescriptors.Clear();
		}

		void Alloc(D3D12_CPU_DESCRIPTOR_HANDLE* _outCpuDescriptorHandle)
		{
			std::lock_guard<std::mutex> lock(mutex);
			DAYDREAM_CORE_ASSERT(freeIndices.Size() > 0, "Descriptor heap is full!");
			UInt64 idx = freeIndices.Last();
			freeIndices.Pop();
			_outCpuDescriptorHandle->ptr = heapStartCpu.ptr + (idx * heapHandleIncrement);
		}

		void Alloc(D3D12_CPU_DESCRIPTOR_HANDLE* _outCpuDescriptorHandle, D3D12_GPU_DESCRIPTOR_HANDLE* _outGpuDescriptorHandle)
		{
			std::lock_guard<std::mutex> lock(mutex);
			DAYDREAM_CORE_ASSERT(freeIndices.Size() > 0, "Descriptor heap is full!");
			DAYDREAM_CORE_ASSERT(heapType != D3D12_DESCRIPTOR_HEAP_TYPE_RTV, "");
			UInt64 idx = freeIndices.Last();
			freeIndices.Pop();
			_outCpuDescriptorHandle->ptr = heapStartCpu.ptr + (idx * heapHandleIncrement);
			_outGpuDescriptorHandle->ptr = heapStartGpu.ptr + (idx * heapHandleIncrement);
		}
		void Free(D3D12_CPU_DESCRIPTOR_HANDLE _outCpuDescriptorHandle)
		{
			std::lock_guard<std::mutex> lock(mutex);
			freeIndices.Add(GetIndex(_outCpuDescriptorHandle));
		}
		void Free(D3D12_CPU_DESCRIPTOR_HANDLE _outCpuDescriptorHandle, D3D12_GPU_DESCRIPTOR_HANDLE _outGpuDescriptorHandle)
		{
			int cpuIndex = (int)((_outCpuDescriptorHandle.ptr - heapStartCpu.ptr) / heapHandleIncrement);
			int gpuIndex = (int)((_outGpuDescriptorHandle.ptr - heapStartGpu.ptr) / heapHandleIncrement);
			DAYDREAM_CORE_ASSERT(cpuIndex == gpuIndex, "");
			std::lock_guard<std::mutex> lock(mutex);
			freeIndices.Add(cpuIndex);
		}

		// Use it instead of Free when the GPU may still read the descriptor.
		// The descriptor can be allocated again after the GPU has finished the current frame.
		void Retire(D3D12_CPU_DESCRIPTOR_HANDLE _cpuHandle)
		{
			if (_cpuHandle.ptr == 0) return;
			std::lock_guard<std::mutex> lock(mutex);
			retiredDescriptors.Add({ GetIndex(_cpuHandle), 0 });
		}

		// _submittedValue: the fence value that is signaled after all work submitted so far.
		// _completedValue: the fence value that the GPU has already reached.
		void ReclaimRetired(UInt64 _submittedValue, UInt64 _completedValue)
		{
			std::lock_guard<std::mutex> lock(mutex);
			size_t remaining = 0;
			for (RetiredDescriptor& retired : retiredDescriptors)
			{
				if (retired.fenceValue == 0) retired.fenceValue = _submittedValue;

				if (retired.fenceValue <= _completedValue) freeIndices.Add(retired.index);
				else retiredDescriptors[remaining++] = retired;
			}
			retiredDescriptors.Resize(remaining);
		}
	private:
		struct RetiredDescriptor
		{
			UInt32 index = 0;
			UInt64 fenceValue = 0; // 0 : no fence value yet
		};

		UInt32 GetIndex(D3D12_CPU_DESCRIPTOR_HANDLE _cpuHandle) const
		{
			UInt64 index = (_cpuHandle.ptr - heapStartCpu.ptr) / heapHandleIncrement;
			DAYDREAM_CORE_ASSERT(index < numDescriptors, "The descriptor is not from this heap!");
			return (UInt32)index;
		}

		ID3D12DescriptorHeap*		heap = nullptr;
		D3D12_DESCRIPTOR_HEAP_TYPE  heapType = D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES;
		D3D12_CPU_DESCRIPTOR_HANDLE heapStartCpu;
		D3D12_GPU_DESCRIPTOR_HANDLE heapStartGpu;
		UInt64                    heapHandleIncrement;
		UInt32                    numDescriptors = 0;
		std::mutex						mutex;
		Array<UInt32>					freeIndices;
		Array<RetiredDescriptor>		retiredDescriptors;
	};


	struct DynamicDescriptorHeapAllocator
	{
		// 반환값을 담을 간단한 구조체
		struct Allocation 
		{
			D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle;
			D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle;
		};

		ID3D12DescriptorHeap*		heap = nullptr;
		UINT                        heapHandleIncrement = 0;
		UINT                        numDescriptors = 0;

		UINT                          currentOffset = 0;

		D3D12_CPU_DESCRIPTOR_HANDLE   heapStartCpu;
		D3D12_GPU_DESCRIPTOR_HANDLE   heapStartGpu;

		void Create(ID3D12Device* _device, ID3D12DescriptorHeap* _heap)
		{
			heap = _heap;
			D3D12_DESCRIPTOR_HEAP_DESC desc = heap->GetDesc();

			DAYDREAM_CORE_ASSERT(desc.Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, "Dynamic heap must be shader visible!");

			heapHandleIncrement = _device->GetDescriptorHandleIncrementSize(desc.Type);
			numDescriptors = desc.NumDescriptors;

			heapStartCpu = heap->GetCPUDescriptorHandleForHeapStart();
			heapStartGpu = heap->GetGPUDescriptorHandleForHeapStart();
			currentOffset = 0;
		}

		void Destroy()
		{
			heap = nullptr;
		}

		void BeginFrame()
		{
			currentOffset = 0;
		}

		Allocation Alloc(UINT _count = 1)
		{
			// 남은 공간이 충분한지 확인
			DAYDREAM_CORE_ASSERT(currentOffset + _count <= numDescriptors, "Dynamic heap is full!");

			// 현재 위치를 기준으로 핸들 계산
			D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle; 
			D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle;

			cpuHandle.ptr = heapStartCpu.ptr + currentOffset * heapHandleIncrement;
			gpuHandle.ptr = heapStartGpu.ptr + currentOffset * heapHandleIncrement;

			// 다음 할당을 위해 오프셋을 이동
			currentOffset += _count;

			// 할당된 블록의 시작 핸들들을 반환
			return { cpuHandle, gpuHandle };
		}
	};
}