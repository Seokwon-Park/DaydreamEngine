#include "DaydreamPCH.h"
#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Core/DeletionQueue.h"
#include "Daydream/Graphics/Core/UploadQueue.h"

namespace Daydream
{
	GPUBuffer::GPUBuffer(const BufferDesc& _desc)
	{
		desc = _desc;
	}

	Buffer::Buffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer)
		: buffer(Move(_buffer)), deletionQueue(&_device.GetDeletionQueue())
	{
	}

	void Buffer::DeferredDestroy(Buffer* _buffer)
	{
		if (_buffer != nullptr) _buffer->deletionQueue->Enqueue(_buffer);
	}

	VertexBuffer::VertexBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer, UInt32 _stride)
		:Buffer(_device, Move(_buffer)), stride(_stride)
	{

	}

	UniquePtr<VertexBuffer> VertexBuffer::CreateDynamic(RenderDevice& _device, UInt32 _size, UInt32 _stride, const void* _initialData, UInt32 _initialDataSize)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Vertex;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		if (gpuBuffer == nullptr) return nullptr;
		UniquePtr<VertexBuffer> vertexBuffer = MakeUnique<VertexBuffer>(_device, Move(gpuBuffer), _stride);

		if (_initialData != nullptr && _initialDataSize > 0)
			vertexBuffer->UpdateData(_initialData, _initialDataSize);

		return vertexBuffer;
	}
	UniquePtr<VertexBuffer> VertexBuffer::CreateStatic(RenderDevice& _device, UInt32 _size, UInt32 _stride, const void* _initialData)
	{
		DAYDREAM_CORE_ASSERT(_initialData, "Static Vertex Buffer must have initial data!");

		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Vertex;
		desc.memoryUsage = MemoryUsage::Static;
		desc.size = _size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		if (gpuBuffer == nullptr) return nullptr;
		UniquePtr<VertexBuffer> vertexBuffer = MakeUnique<VertexBuffer>(_device, Move(gpuBuffer), _stride);
		if (!_device.GetUploadQueue().UploadToBuffer(*vertexBuffer->GetGPUBuffer(), _initialData, _size, ResourceState::VertexBuffer)) return nullptr;
		return vertexBuffer;
	}

	IndexBuffer::IndexBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer, UInt32 _indexCount)
		:Buffer(_device, Move(_buffer)), indexCount(_indexCount)
	{
	}

	UniquePtr<IndexBuffer> IndexBuffer::Create(RenderDevice& _device, const UInt32* _indices, UInt32 _count)
	{
		const UInt32 size = sizeof(UInt32) * _count;

		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Index;
		desc.memoryUsage = MemoryUsage::Static;
		desc.size = size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		if (gpuBuffer == nullptr) return nullptr;
		UniquePtr<IndexBuffer> indexBuffer = MakeUnique<IndexBuffer>(_device, Move(gpuBuffer), _count);
		if (!_device.GetUploadQueue().UploadToBuffer(*indexBuffer->GetGPUBuffer(), _indices, size, ResourceState::IndexBuffer)) return nullptr;
		return indexBuffer;
	}

	ConstantBuffer::ConstantBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer)
		:Buffer(_device, Move(_buffer))
	{
	}

	UniquePtr<ConstantBuffer> ConstantBuffer::Create(RenderDevice& _device, UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Constant;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		if (gpuBuffer == nullptr) return nullptr;
		UniquePtr<ConstantBuffer> constantBuffer = MakeUnique<ConstantBuffer>(_device, Move(gpuBuffer));
		return constantBuffer;
	}

	StructuredBuffer::StructuredBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer)
		:Buffer(_device, Move(_buffer))
	{
	}

	UniquePtr<StructuredBuffer> StructuredBuffer::Create(RenderDevice& _device, UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::ShaderResource;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		if (gpuBuffer == nullptr) return nullptr;
		return MakeUnique<StructuredBuffer>(_device, Move(gpuBuffer));
	}

	UploadBuffer::UploadBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer)
		:Buffer(_device, Move(_buffer))
	{

	}

	UploadBuffer::~UploadBuffer()
	{
	}

	UniquePtr<UploadBuffer> UploadBuffer::Create(RenderDevice& _device, UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::None;
		desc.memoryUsage = MemoryUsage::Upload;
		desc.size = _size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		if (gpuBuffer == nullptr) return nullptr;
		UniquePtr<UploadBuffer> uploadBuffer = MakeUnique<UploadBuffer>(_device, Move(gpuBuffer));
		return uploadBuffer;
	}

	ReadbackBuffer::ReadbackBuffer(RenderDevice& _device, UniquePtr<GPUBuffer> _buffer)
		:Buffer(_device, Move(_buffer))
	{
	}

	ReadbackBuffer::~ReadbackBuffer()
	{
	}

	UniquePtr<ReadbackBuffer> ReadbackBuffer::Create(RenderDevice& _device, UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::None;
		desc.memoryUsage = MemoryUsage::Readback;
		desc.size = _size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		if (gpuBuffer == nullptr) return nullptr;
		UniquePtr<ReadbackBuffer> readbackBuffer = MakeUnique<ReadbackBuffer>(_device, Move(gpuBuffer));
		return readbackBuffer;
	}
}


