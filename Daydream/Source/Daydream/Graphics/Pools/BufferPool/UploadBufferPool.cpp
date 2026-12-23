#include "DaydreamPCH.h"
#include "UploadBufferPool.h"

namespace Daydream
{
	UploadBufferPool::UploadBufferPool()
	{
	}

	UploadBufferPool::~UploadBufferPool()
	{
	}
	UniquePtr<UploadBuffer> UploadBufferPool::RequestBuffer(UInt32 _size)
	{
		UniquePtr<UploadBuffer> buffer;
		if (!freeQueue[_size].IsEmpty())
		{
			buffer = freeQueue[_size].Dequeue().payload;
		}
		else
		{
			buffer = UploadBuffer::Create(_size);
		}

		return buffer;
	}
}

