#include "DaydreamPCH.h"
#include "ConstantBufferPool.h"

namespace Daydream
{
	ConstantBufferPool::ConstantBufferPool(RenderDevice& _device)
		: device(_device)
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
			buffer = ConstantBuffer::Create(device, _size);
		}

		return buffer;
	}
}

