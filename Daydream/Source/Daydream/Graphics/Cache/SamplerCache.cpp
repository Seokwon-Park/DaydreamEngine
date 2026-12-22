#include "DaydreamPCH.h"
#include "SamplerCache.h"

#include "xxhash.h"

namespace Daydream
{
	SamplerCache::SamplerCache()
	{
	}

	SamplerCache::~SamplerCache()
	{
	
	}

	Shared<Sampler> SamplerCache::CreateResource(const SamplerDesc& _key)
	{
		return Sampler::Create(_key);
	}

	UInt64 SamplerHash::operator()(const SamplerDesc& _desc) const
	{
		return XXH64(&_desc, sizeof(SamplerDesc), 0);
	}

}