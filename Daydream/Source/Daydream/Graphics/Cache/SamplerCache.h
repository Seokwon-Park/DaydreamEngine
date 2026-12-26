#pragma once

#include "GraphicsResourceCache.h"
#include "Daydream/Graphics/Resources/Sampler.h"

namespace Daydream
{
	class RenderDevice;

	struct SamplerHash
	{
		UInt64 operator()(const SamplerDesc& _desc) const;
	};

	class SamplerCache : public GraphicsResourceCache<SamplerDesc, Sampler, SamplerHash>
	{
	public:
		explicit SamplerCache(RenderDevice& _device);
		virtual ~SamplerCache();

		virtual UniquePtr<Sampler> CreateResource(const SamplerDesc& _key) override;

	private:
		RenderDevice& device;
	};
}