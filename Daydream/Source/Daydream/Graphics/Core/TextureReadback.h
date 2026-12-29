#pragma once

#include "Base/Container/Array.h"

namespace Daydream
{
	class GPUTexture;
	class ReadbackBuffer;
	class RenderContext;
	class RenderDevice;

	// GPU가 그린 그림을 CPU로 가져온다. Renderer::ReadTexture나 ReadWindow가 돌려준다.
	// 부른 뒤 Renderer::ReadbackDelay 프레임이 지나면 Renderer::WaitForRenderThread를 부르고 읽는다
	class TextureReadback
	{
	public:
		explicit TextureReadback(RenderDevice& _device);   // 장치는 이것보다 오래 살아야 한다
		~TextureReadback();

		TextureReadback(const TextureReadback&) = delete;
		TextureReadback& operator=(const TextureReadback&) = delete;

		UInt32 GetWidth() const { return width; }
		UInt32 GetHeight() const { return height; }
		// 맨 위 줄부터 빈틈없이 이어지는 RGBA 8비트. 가져오지 못했으면 비어 있다
		const Array<UInt8>& GetPixels() const { return pixels; }
	private:
		friend class Renderer;

		// 렌더 명령을 실행하는 스레드에서 부른다. Read는 Copy를 담은 명령을 GPU가 끝낸 뒤에 부른다
		void Copy(RenderContext& _context, GPUTexture& _texture, UInt32 _width, UInt32 _height, bool _isBottomUp);
		void Read();

		RenderDevice& device;
		UniquePtr<ReadbackBuffer> buffer;
		UInt32 width = 0;
		UInt32 height = 0;
		UInt32 rowPitch = 0;
		bool isBottomUp = false;
		Array<UInt8> pixels;
	};
}
