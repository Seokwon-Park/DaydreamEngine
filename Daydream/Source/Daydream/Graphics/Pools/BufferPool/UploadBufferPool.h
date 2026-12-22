#pragma once

#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Pools/ResourcePoolBase.h"
#include "BufferPoolHandle.h"

namespace Daydream
{
	class UploadBufferPool : public ResourcePoolBase<UInt32, UniquePtr<UploadBuffer>>
	{
	public:
		UploadBufferPool();
		virtual ~UploadBufferPool();

		UniquePtr<UploadBuffer> RequestBuffer(UInt32 _size);
	protected:

	private:
	};
}
