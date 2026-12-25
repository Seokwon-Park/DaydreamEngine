#pragma once

#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Pools/ResourcePoolBase.h"

namespace Daydream
{
	class StructuredBufferPool : public ResourcePoolBase<UInt32, UniquePtr<StructuredBuffer>>
	{
	public:
		explicit StructuredBufferPool(RenderDevice& _device) : device(_device) {}

		// The buffer can be bigger than _size. Return it with its own size as the key.
		UniquePtr<StructuredBuffer> RequestBuffer(UInt32 _size);
	private:
		RenderDevice& device;
	};
}
