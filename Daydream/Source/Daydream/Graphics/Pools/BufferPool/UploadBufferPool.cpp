#include "DaydreamPCH.h"
#include "UploadBufferPool.h"

namespace Daydream
{
	UploadBufferPool::UploadBufferPool(RenderDevice& _device)
		: device(_device)
	{
	}

	UploadBufferPool::~UploadBufferPool()
	{
	}
	UniquePtr<UploadBuffer> UploadBufferPool::RequestBuffer(UInt32 _size)
	{
		UniquePtr<UploadBuffer> buffer;
		if (!TakeFree(_size, buffer))
		{
			buffer = UploadBuffer::Create(device, _size);
		}

		return buffer;
	}
}

