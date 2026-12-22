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
	Unique<UploadBuffer> UploadBufferPool::RequestBuffer(UInt32 _size)
	{
		Unique<UploadBuffer> buffer;
		if (!freeQueue[_size].empty())
		{
			buffer = std::move(freeQueue[_size].front().payload);
			freeQueue[_size].pop();
		}
		else
		{
			buffer = UploadBuffer::Create(_size);
		}

		return buffer;
	}
}

