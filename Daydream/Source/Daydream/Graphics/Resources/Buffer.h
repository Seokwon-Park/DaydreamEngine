#pragma once

#include "Daydream/Enum/RendererEnums.h"
#include "GPUResource.h"

namespace Daydream
{
	class DeletionQueue;
	class RenderDevice;

	struct BufferDesc
	{
		UInt64 size = 0;
		BufferUsage bufferUsage = BufferUsage::None;
		MemoryUsage memoryUsage = MemoryUsage::Static;
	};


	class GPUBuffer : public GPUResource
	{
	public:
		GPUBuffer(const BufferDesc& _desc);
		virtual ~GPUBuffer() {}

		virtual void UpdateData(const void* _data, UInt32 _size) = 0;
		// MemoryUsage::Readback만 된다. GPU가 이 버퍼에 다 쓴 뒤에 렌더 명령을 실행하는 스레드에서 부른다. 장치를 잃었으면 false
		virtual bool ReadData(void* _outData, UInt32 _size) = 0;

		inline UInt64 GetSize() const { return desc.size; }

		const BufferDesc& GetDesc() const { return desc; }
	protected:
		BufferDesc desc;
		void* mappedData = nullptr;
	};

	// 아래 종류들의 Create는 만들지 못하면 nullptr을 돌려준다. 이유는 RenderDevice가 로그에 남긴다
	class Buffer
	{
	public:
		Buffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer);
		virtual ~Buffer() = default;

		// UniquePtr이 삭제할 때 부른다. GPU가 다 쓴 뒤에 삭제
		static void DeferredDestroy(Buffer* _buffer);

		inline void UpdateData(const void* _data, UInt32 _size)
		{
			// The graphics APIs copy without looking at the size, so more data would overwrite other memory.
			DAYDREAM_CORE_CHECK(_size <= buffer->GetSize(), "{} bytes don't fit in a buffer of {} bytes!", _size, buffer->GetSize());
			buffer->UpdateData(_data, _size);
		}
		inline GPUBuffer* GetGPUBuffer() const { return buffer.Get(); }
		inline UInt64 GetSize() const { return buffer->GetSize(); }
	protected:
		UniquePtr<GPUBuffer> buffer;
	private:
		DeletionQueue* deletionQueue;
	};


	class VertexBuffer : public Buffer
	{
	public:
		VertexBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer, UInt32 _stride);
		~VertexBuffer() {}

		inline UInt32 GetStride() const { return stride; };

		static UniquePtr<VertexBuffer> CreateDynamic(RenderDevice& _device, UInt32 _size, UInt32 _stride, const void* _initialData = nullptr, UInt32 _initialDataSize = 0);
		static UniquePtr<VertexBuffer> CreateStatic(RenderDevice& _device, UInt32 _size, UInt32 _stride, const void* _initialData);
	private:
		UInt32 stride;
	};

	class IndexBuffer : public Buffer
	{
	public:
		IndexBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer, UInt32 _indexCount);
		~IndexBuffer() {}

		UInt32 GetIndexCount() const { return indexCount; }

		static UniquePtr<IndexBuffer> Create(RenderDevice& _device, const UInt32* _indices, UInt32 _count);
	private:
		UInt32 indexCount;

	};

	class ConstantBuffer : public Buffer
	{
	public:
		ConstantBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer);
		~ConstantBuffer() {}

		static UniquePtr<ConstantBuffer> Create(RenderDevice& _device, UInt32 _size);
		template <typename T>
		static UniquePtr<ConstantBuffer> Create(RenderDevice& _device) { return Create(_device, sizeof(T)); }
	protected:
	};

	// An array of any length that shaders read as StructuredBuffer<T>.
	class StructuredBuffer : public Buffer
	{
	public:
		StructuredBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer);
		~StructuredBuffer() {}

		static UniquePtr<StructuredBuffer> Create(RenderDevice& _device, UInt32 _size);
	};

	class UploadBuffer : public Buffer
	{
	public:
		UploadBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer);
		~UploadBuffer();

		static UniquePtr<UploadBuffer> Create(RenderDevice& _device, UInt32 _size);
	protected:
	};

	class ReadbackBuffer : public Buffer
	{
	public:
		ReadbackBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer);
		~ReadbackBuffer();

		bool ReadData(void* _outData, UInt32 _size)
		{
			DAYDREAM_CORE_CHECK(_size <= buffer->GetSize(), "Can't read {} bytes from a buffer of {} bytes!", _size, buffer->GetSize());
			return buffer->ReadData(_outData, _size);
		}

		static UniquePtr<ReadbackBuffer> Create(RenderDevice& _device, UInt32 _size);
	protected:
	};

}

