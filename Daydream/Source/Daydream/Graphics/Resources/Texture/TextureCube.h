#pragma once

#include "Texture.h"

namespace Daydream
{
	class TextureCube : public Texture
	{
	public:
		ASSET_CLASS_TYPE(TextureCube)
			TextureCube(RenderDevice& _device, UniquePtr<GPUTexture> _texture, const SamplerDesc& _sampler);
		virtual ~TextureCube();

		static UniquePtr<TextureCube> Create(RenderDevice& _device, const Texture2DDesc& _desc);
	protected:

	};
}