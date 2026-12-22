#pragma once

namespace Daydream
{


    struct SamplerDesc
    {
        FilterMode minFilter = FilterMode::Linear;
        FilterMode magFilter = FilterMode::Linear;
        FilterMode mipFilter = FilterMode::Linear;

        WrapMode wrapU = WrapMode::Repeat;
        WrapMode wrapV = WrapMode::Repeat;
        WrapMode wrapW = WrapMode::Repeat;

        float minLod = 0.0f;
        float maxLod = 1000.0f;
        float lodBias = 0.0f;

        float maxAnisotropy = 1.0f;
        bool comparisonEnable = false;
        ComparisonFunc comparisonFunc = ComparisonFunc::Never;
        float borderColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

        bool operator==(const SamplerDesc&) const = default;

        // For textures that must not repeat at the edges: render targets, lookup tables.
        static SamplerDesc ClampToEdge()
        {
            SamplerDesc desc{};
            desc.wrapU = WrapMode::ClampToEdge;
            desc.wrapV = WrapMode::ClampToEdge;
            desc.wrapW = WrapMode::ClampToEdge;
            return desc;
        }
    };

	class Sampler
	{
	public:
		virtual ~Sampler() = default;

        static UniquePtr<Sampler> Create(const SamplerDesc& _desc);
	private:

	};
}