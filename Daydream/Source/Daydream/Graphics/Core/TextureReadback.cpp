#include "DaydreamPCH.h"
#include "TextureReadback.h"

#include "Daydream/Graphics/Core/RenderContext.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Resources/Buffer.h"

namespace Daydream
{
	namespace
	{
		constexpr UInt32 BytesPerPixel = 4;
	}

	TextureReadback::TextureReadback(RenderDevice& _device)
		: device(_device)
	{
	}

	TextureReadback::~TextureReadback() = default;

	void TextureReadback::Copy(RenderContext& _context, GPUTexture& _texture, UInt32 _width, UInt32 _height, bool _isBottomUp)
	{
		DAYDREAM_CORE_ASSERT(_texture.GetFormat() == RenderFormat::R8G8B8A8_UNORM, "Only R8G8B8A8_UNORM textures can be read!");
		DAYDREAM_CORE_ASSERT(_width <= _texture.GetWidth() && _height <= _texture.GetHeight(), "The texture is smaller than the part to read!");

		width = _width;
		height = _height;
		isBottomUp = _isBottomUp;
		rowPitch = device.GetAlignedRowPitch(width, _texture.GetFormat());
		buffer = ReadbackBuffer::Create(device, rowPitch * height);
		if (buffer == nullptr) return;   // Read가 빈 그림을 준다

		const ResourceState state = _texture.GetState();
		_context.TransitionTextureState(&_texture, ResourceState::CopySource);
		_context.CopyTextureToBuffer(&_texture, width, height, buffer->GetGPUBuffer());
		_context.TransitionTextureState(&_texture, state);
	}

	void TextureReadback::Read()
	{
		if (buffer == nullptr) return;   // 읽을 수 없는 창이었거나 버퍼를 만들지 못했다

		Array<UInt8> rows(rowPitch * height);
		if (!buffer->ReadData(rows.Data(), static_cast<UInt32>(rows.Size()))) return;
		buffer = nullptr;

		const UInt32 rowSize = width * BytesPerPixel;
		pixels.Resize(rowSize * height);
		for (UInt32 y = 0; y < height; y++)
		{
			const UInt32 row = isBottomUp ? height - 1 - y : y;
			memcpy(pixels.Data() + y * rowSize, rows.Data() + row * rowPitch, rowSize);
		}
	}
}
