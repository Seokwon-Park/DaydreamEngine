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

	VertexBuffer::VertexBuffer(Unique<GPUBuffer> _buffer, UInt32 _stride)
		:Buffer(std::move(_buffer)), stride(_stride)
	{

	}

	Unique<VertexBuffer> VertexBuffer::CreateDynamic(UInt32 _size, UInt32 _stride, const void* _initialData, UInt32 _initialDataSize)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Vertex;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		Unique<GPUBuffer> gpuBuffer = Renderer::GetRenderDevice()->CreateGPUBuffer(desc);
		Unique<VertexBuffer> vertexBuffer = MakeUnique<VertexBuffer>(std::move(gpuBuffer), _stride);

		if (_initialData != nullptr && _initialDataSize > 0)
			vertexBuffer->UpdateData(_initialData, _initialDataSize);

		return vertexBuffer;
	}
	Unique<VertexBuffer> VertexBuffer::CreateStatic(UInt32 _size, UInt32 _stride, const void* _initialData)
	{
		DAYDREAM_CORE_ASSERT(_initialData, "Static Vertex Buffer must have initial data!");

		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Vertex;
		desc.memoryUsage = MemoryUsage::Static;
		desc.size = _size;

		Unique<GPUBuffer> gpuBuffer = Renderer::GetRenderDevice()->CreateGPUBuffer(desc);
		Unique<VertexBuffer> vertexBuffer = MakeUnique<VertexBuffer>(std::move(gpuBuffer), _stride);
		Unique<UploadBuffer> uploadBuffer = Renderer::GetUploadBufferPool()->RequestBuffer(_size);
		uploadBuffer->UpdateData(_initialData, _size);

		// 명령이 실행되기 전에 둘 다 버려져도 풀과 삭제 대기열이 GPU가 다 쓸 때까지 살려 둔다
		Renderer::EnqueuePreFrameCommand([source = uploadBuffer.get(), dest = vertexBuffer.get(), _size]()
			{
				Renderer::TransitionBufferState(dest, ResourceState::CopyDest);
				Renderer::CopyBuffer(source, dest, _size, 0, 0);
				Renderer::TransitionBufferState(dest, ResourceState::VertexBuffer);
			});

		Renderer::GetUploadBufferPool()->ReturnResource(desc.size, std::move(uploadBuffer));

		return vertexBuffer;
	}

	IndexBuffer::IndexBuffer(Unique<GPUBuffer> _buffer, UInt32 _indexCount)
		:Buffer(std::move(_buffer)), indexCount(_indexCount)
	{
	}

	Unique<IndexBuffer> IndexBuffer::Create(const UInt32* _indices, UInt32 _count)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Index;
		desc.memoryUsage = MemoryUsage::Static;
		desc.size = sizeof(UInt32) * _count;

		Unique<GPUBuffer> gpuBuffer = Renderer::GetRenderDevice()->CreateGPUBuffer(desc);
		Unique<IndexBuffer> indexBuffer = MakeUnique<IndexBuffer>(std::move(gpuBuffer), _count);
		Unique<UploadBuffer> uploadBuffer = Renderer::GetUploadBufferPool()->RequestBuffer(desc.size);
		uploadBuffer->UpdateData(_indices, desc.size);

		Renderer::EnqueuePreFrameCommand([source = uploadBuffer.get(), dest = indexBuffer.get(), size = desc.size]()
			{
				Renderer::TransitionBufferState(dest, ResourceState::CopyDest);
				Renderer::CopyBuffer(source, dest, size, 0, 0);
				Renderer::TransitionBufferState(dest, ResourceState::IndexBuffer);
			}
		);

		Renderer::GetUploadBufferPool()->ReturnResource(desc.size, std::move(uploadBuffer));

		return indexBuffer;
	}

	ConstantBuffer::ConstantBuffer(Unique<GPUBuffer> _buffer)
		:Buffer(std::move(_buffer))
	{
	}

	Unique<ConstantBuffer> ConstantBuffer::Create(UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::Constant;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		Unique<GPUBuffer> gpuBuffer = Renderer::GetRenderDevice()->CreateGPUBuffer(desc);
		Unique<ConstantBuffer> constantBuffer = MakeUnique<ConstantBuffer>(std::move(gpuBuffer));
		return constantBuffer;
	}

	UploadBuffer::UploadBuffer(Unique<GPUBuffer> _buffer)
		:Buffer(std::move(_buffer))
	{

	}

	UploadBuffer::~UploadBuffer()
	{
	}

	Unique<UploadBuffer> UploadBuffer::Create(UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::None;
		desc.memoryUsage = MemoryUsage::Upload;
		desc.size = _size;

		Unique<GPUBuffer> gpuBuffer = Renderer::GetRenderDevice()->CreateGPUBuffer(desc);
		Unique<UploadBuffer> uploadBuffer = MakeUnique<UploadBuffer>(std::move(gpuBuffer));
		return uploadBuffer;
	}

	ReadbackBuffer::ReadbackBuffer(Unique<GPUBuffer> _buffer)
		:Buffer(std::move(_buffer))
	{
	}

	ReadbackBuffer::~ReadbackBuffer()
	{
	}

	Unique<ReadbackBuffer> ReadbackBuffer::Create(UInt32 _size)
	{
		BufferDesc desc{};
		desc.bufferUsage = BufferUsage::None;
		desc.memoryUsage = MemoryUsage::Dynamic;
		desc.size = _size;

		Unique<GPUBuffer> gpuBuffer = Renderer::GetRenderDevice()->CreateGPUBuffer(desc);
		Unique<ReadbackBuffer> constantBuffer = MakeUnique<ReadbackBuffer>(std::move(gpuBuffer));
		return constantBuffer;
	}
}


