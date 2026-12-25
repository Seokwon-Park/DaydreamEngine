#include "DaydreamPCH.h"
#include "StructuredBufferPool.h"

#include <bit>

namespace Daydream
{
	UniquePtr<StructuredBuffer> StructuredBufferPool::RequestBuffer(UInt32 _size)
	{
		// Rounded up, so a buffer still fits after a few elements are added.
		constexpr UInt32 MinSize = 256;
		const UInt32 size = std::bit_ceil(Math::Max(_size, MinSize));

		UniquePtr<StructuredBuffer> buffer;
		if (!TakeFree(size, buffer))
		{
			buffer = StructuredBuffer::Create(device, size);
		}

		return buffer;
	}
}
