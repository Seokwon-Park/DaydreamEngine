#include "DaydreamPCH.h"
#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Core/DeletionQueue.h"

#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Graphics/Core/RenderContext.h"

namespace Daydream
{
	GPUBuffer::GPUBuffer(const BufferDesc& _desc)
	{
		desc = _desc;
	}

	void Buffer::DeferredDestroy(Buffer* _buffer)
	{
		DeletionQueue::Enqueue(_buffer);
	}

	VertexBuffer::VertexBuffer(UniquePtr<GPUBuffer> _buffer, UInt32 _stride)
		:Buffer(Move(_buffer)), stride(_stride)
	{

	}

	UniquePtr<VertexBuffer> VertexBuffer::CreateDynamic(RenderDevice& _device, UInt32 _size, UInt32 _stride, const void* _initialData, UInt32 _initialDataSize)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Vertex;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		UniquePtr<VertexBuffer> vertexBuffer = MakeUnique<VertexBuffer>(Move(gpuBuffer), _stride);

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
		UniquePtr<VertexBuffer> vertexBuffer = MakeUnique<VertexBuffer>(Move(gpuBuffer), _stride);
		UniquePtr<UploadBuffer> uploadBuffer = Renderer::GetUploadBufferPool()->RequestBuffer(_size);
		uploadBuffer->UpdateData(_initialData, _size);

		// 명령이 실행되기 전에 둘 다 버려져도 풀과 삭제 대기열이 GPU가 다 쓸 때까지 살려 둔다
		Renderer::EnqueuePreFrameCommand([source = uploadBuffer.Get(), dest = vertexBuffer.Get(), _size]()
			{
				Renderer::TransitionBufferState(dest, ResourceState::CopyDest);
				Renderer::CopyBuffer(source, dest, _size, 0, 0);
				Renderer::TransitionBufferState(dest, ResourceState::VertexBuffer);
			});

		Renderer::GetUploadBufferPool()->ReturnResource(desc.size, Move(uploadBuffer));

		return vertexBuffer;
	}

	IndexBuffer::IndexBuffer(UniquePtr<GPUBuffer> _buffer, UInt32 _indexCount)
		:Buffer(Move(_buffer)), indexCount(_indexCount)
	{
	}

	UniquePtr<IndexBuffer> IndexBuffer::Create(RenderDevice& _device, const UInt32* _indices, UInt32 _count)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Index;
		desc.memoryUsage = MemoryUsage::Static;
		desc.size = sizeof(UInt32) * _count;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		UniquePtr<IndexBuffer> indexBuffer = MakeUnique<IndexBuffer>(Move(gpuBuffer), _count);
		UniquePtr<UploadBuffer> uploadBuffer = Renderer::GetUploadBufferPool()->RequestBuffer(desc.size);
		uploadBuffer->UpdateData(_indices, desc.size);

		Renderer::EnqueuePreFrameCommand([source = uploadBuffer.Get(), dest = indexBuffer.Get(), size = desc.size]()
			{
				Renderer::TransitionBufferState(dest, ResourceState::CopyDest);
				Renderer::CopyBuffer(source, dest, size, 0, 0);
				Renderer::TransitionBufferState(dest, ResourceState::IndexBuffer);
			}
		);

		Renderer::GetUploadBufferPool()->ReturnResource(desc.size, Move(uploadBuffer));

		return indexBuffer;
	}

	ConstantBuffer::ConstantBuffer(UniquePtr<GPUBuffer> _buffer)
		:Buffer(Move(_buffer))
	{
	}

	UniquePtr<ConstantBuffer> ConstantBuffer::Create(RenderDevice& _device, UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Constant;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		UniquePtr<ConstantBuffer> constantBuffer = MakeUnique<ConstantBuffer>(Move(gpuBuffer));
		return constantBuffer;
	}

	StructuredBuffer::StructuredBuffer(UniquePtr<GPUBuffer> _buffer)
		:Buffer(Move(_buffer))
	{
	}

	UniquePtr<StructuredBuffer> StructuredBuffer::Create(RenderDevice& _device, UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::ShaderResource;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		return MakeUnique<StructuredBuffer>(_device.CreateGPUBuffer(desc));
	}

	UploadBuffer::UploadBuffer(UniquePtr<GPUBuffer> _buffer)
		:Buffer(Move(_buffer))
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
		UniquePtr<UploadBuffer> uploadBuffer = MakeUnique<UploadBuffer>(Move(gpuBuffer));
		return uploadBuffer;
	}

	ReadbackBuffer::ReadbackBuffer(UniquePtr<GPUBuffer> _buffer)
		:Buffer(Move(_buffer))
	{
	}

	ReadbackBuffer::~ReadbackBuffer()
	{
	}

	UniquePtr<ReadbackBuffer> ReadbackBuffer::Create(RenderDevice& _device, UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::None;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		UniquePtr<GPUBuffer> gpuBuffer = _device.CreateGPUBuffer(desc);
		UniquePtr<ReadbackBuffer> constantBuffer = MakeUnique<ReadbackBuffer>(Move(gpuBuffer));
		return constantBuffer;
	}
}


