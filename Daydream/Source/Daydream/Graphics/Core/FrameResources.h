#pragma once

#include "Daydream/Graphics/Pools/BufferPool/ConstantBufferPool.h"
#include "Daydream/Graphics/Pools/BufferPool/StructuredBufferPool.h"
#include "Daydream/Graphics/Pools/TexturePool/Texture2DPool.h"

namespace Daydream
{
	// 한 프레임에만 쓰는 버퍼와 텍스처. 쓰고 돌려주면 다음 프레임에서 다시 쓴다.
	// 명령을 적은 뒤 바로 돌려줘도 된다. 실행이 끝나기 전에는 지우지 않는다
	class FrameResources
	{
	public:
		explicit FrameResources(RenderDevice& _device);

		Texture2DPool& GetTextures() { return textures; }
		ConstantBufferPool& GetConstantBuffers() { return constantBuffers; }
		StructuredBufferPool& GetStructuredBuffers() { return structuredBuffers; }

		void SetRecordingFrame(UInt32 _frame);
	private:
		Texture2DPool textures;
		ConstantBufferPool constantBuffers;
		StructuredBufferPool structuredBuffers;
	};
}
