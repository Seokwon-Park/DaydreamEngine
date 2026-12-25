#pragma once

#include "Texture.h"

namespace Daydream
{
	class Texture2D : public Texture
	{
	public:
		ASSET_CLASS_TYPE(Texture2D)
		Texture2D(RenderDevice& _device, UniquePtr<GPUTexture> _texture, const SamplerDesc& _sampler);
		virtual ~Texture2D() = default;

		static UniquePtr<Texture2D> Create(RenderDevice& _device, const Texture2DDesc& _desc, const void* _initialData = {});
	protected:
		Texture2D() = default;
	};
}
