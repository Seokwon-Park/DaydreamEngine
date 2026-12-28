#pragma once

#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Pools/ResourcePoolBase.h"
#include "BufferPoolHandle.h"

namespace Daydream
{
	class ConstantBufferPool : public ResourcePoolBase<UInt32, UniquePtr<ConstantBuffer>>
	{
	public:
		explicit ConstantBufferPool(RenderDevice& _device);
		virtual ~ConstantBufferPool();

		UniquePtr<ConstantBuffer> RequestBuffer(UInt32 _size);
	private:
		RenderDevice& device;
	};
}
