#pragma once

#include "Texture.h"

namespace Daydream
{
	class TextureCube : public Texture
	{
	public:
		ASSET_CLASS_TYPE(TextureCube)
			TextureCube(Unique<GPUTexture> _texture);
		virtual ~TextureCube();

		static Unique<TextureCube> Create(const Texture2DDesc& _desc);
	protected:

	};
}