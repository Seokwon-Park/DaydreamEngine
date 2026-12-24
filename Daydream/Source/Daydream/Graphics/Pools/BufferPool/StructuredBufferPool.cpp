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

		auto& freeBuffers = freeQueue[size];
		return freeBuffers.IsEmpty() ? StructuredBuffer::Create(size) : freeBuffers.Dequeue().payload;
	}
}
