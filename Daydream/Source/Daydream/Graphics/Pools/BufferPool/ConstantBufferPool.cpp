#include "DaydreamPCH.h"
#include "ConstantBufferPool.h"

namespace Daydream
{
	ConstantBufferPool::ConstantBufferPool()
	{
	}

	ConstantBufferPool::~ConstantBufferPool()
	{
	}

	UniquePtr<ConstantBuffer> ConstantBufferPool::RequestBuffer(UInt32 _size)
	{
		UniquePtr<ConstantBuffer> buffer;
		if (!TakeFree(_size, buffer))
		{
			buffer = ConstantBuffer::Create(_size);
		}

		return buffer;
	}
}

