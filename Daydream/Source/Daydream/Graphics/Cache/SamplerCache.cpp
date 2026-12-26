#include "DaydreamPCH.h"
#include "SamplerCache.h"

#include "Daydream/Graphics/Core/RenderDevice.h"
#include "DescHasher.h"

namespace Daydream
{
	SamplerCache::SamplerCache(RenderDevice& _device)
		: device(_device)
	{
	}

	SamplerCache::~SamplerCache()
	{
	
	}

	UniquePtr<Sampler> SamplerCache::CreateResource(const SamplerDesc& _key)
	{
		return device.CreateSampler(_key);
	}

	UInt64 SamplerHash::operator()(const SamplerDesc& _desc) const
	{
		// Lists every member, so adding one to SamplerDesc breaks the build here.
		const auto& [minFilter, magFilter, mipFilter, wrapU, wrapV, wrapW, minLod, maxLod, lodBias,
			maxAnisotropy, comparisonEnable, comparisonFunc, borderColor] = _desc;

		DescHasher hasher;
		hasher.Add(minFilter, magFilter, mipFilter, wrapU, wrapV, wrapW, minLod, maxLod, lodBias);
		hasher.Add(maxAnisotropy, comparisonEnable, comparisonFunc);
		hasher.Add(borderColor[0], borderColor[1], borderColor[2], borderColor[3]);
		return hasher.GetHash();
	}

}