#pragma once

#include "Daydream/Enum/RendererEnums.h"
#include "GPUResource.h"

namespace Daydream
{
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

		inline UInt64 GetSize() const { return desc.size; }

		const BufferDesc& GetDesc() const { return desc; }
	protected:
		BufferDesc desc;
		void* mappedData;
	};

	class Buffer
	{
	public:
		Buffer(Unique<GPUBuffer> _buffer) : buffer(std::move(_buffer)) {}
		virtual ~Buffer() = default;

		// Unique가 삭제할 때 부른다. GPU가 다 쓴 뒤에 삭제
		static void DeferredDestroy(Buffer* _buffer);

		inline void UpdateData(const void* _data, UInt32 _size) { buffer->UpdateData(_data, _size); }
		inline GPUBuffer* GetGPUBuffer() const { return buffer.get(); }
		inline UInt64 GetSize() const { return buffer->GetSize(); }
	protected:
		Unique<GPUBuffer> buffer;
	};


	class VertexBuffer : public Buffer
	{
	public:
		VertexBuffer(Unique<GPUBuffer> _buffer, UInt32 _stride);
		~VertexBuffer() {}

		inline UInt32 GetStride() const { return stride; };

		static Unique<VertexBuffer> CreateDynamic(UInt32 _size, UInt32 _stride, const void* _initialData = nullptr, UInt32 _initialDataSize = 0);
		static Unique<VertexBuffer> CreateStatic(UInt32 _size, UInt32 _stride, const void* _initialData);
	private:
		UInt32 stride;
	};

	class IndexBuffer : public Buffer
	{
	public:
		IndexBuffer(Unique<GPUBuffer> _buffer, UInt32 _indexCount);
		~IndexBuffer() {}

		UInt32 GetIndexCount() const { return indexCount; }

		static Unique<IndexBuffer> Create(const UInt32* _indices, UInt32 _count);
	private:
		UInt32 indexCount;

	};

	class ConstantBuffer : public Buffer
	{
	public:
		ConstantBuffer(Unique<GPUBuffer> _buffer);
		~ConstantBuffer() {}

		static Unique<ConstantBuffer> Create(UInt32 _size);
		template <typename T>
		static Unique<ConstantBuffer> Create() { return Create(sizeof(T)); }
	protected:
	};

	class UploadBuffer : public Buffer
	{
	public:
		UploadBuffer(Unique<GPUBuffer> _buffer);
		~UploadBuffer();

		static Unique<UploadBuffer> Create(UInt32 _size);
	protected:
	};

	class ReadbackBuffer : public Buffer
	{
	public:
		ReadbackBuffer(Unique<GPUBuffer> _buffer);
		~ReadbackBuffer();

		static Unique<ReadbackBuffer> Create(UInt32 _size);
	protected:
	};

}

