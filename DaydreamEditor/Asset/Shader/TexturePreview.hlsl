#include "Common/TexturePreview.hlsli"

[[vk::combinedImageSampler]][[vk::binding(2, 0)]]
Texture2D RangeTexture : register(t1);
[[vk::combinedImageSampler]][[vk::binding(2, 0)]]
SamplerState RangeTextureSampler : register(s1);

struct PSOutput
{
    float4 color : SV_Target0;
};

PSOutput PSMain(VSOutput input)
{
    PSOutput output = (PSOutput) 0;

    uint width, height;
    SourceTexture.GetDimensions(width, height);
    const float2 textureSize = float2(width, height);

    // 줄여서 보일 때는 한 픽셀에 들어가는 원본을 고르게 읽어 평균을 낸다
    const float2 footprint = drawSize * fwidth(input.uv);
    const uint2 count = uint2(clamp(ceil(footprint * 0.5), 1.0, 8.0));
    float4 value = float4(0.0, 0.0, 0.0, 0.0);
    for (uint y = 0; y < count.y; ++y)
    {
        for (uint x = 0; x < count.x; ++x)
        {
            const float2 offset = ((float2(x, y) + 0.5) / float2(count) - 0.5) * footprint;
            const float2 position = clamp(input.uv * drawSize + offset, 0.5, drawSize - 0.5);
            value += SourceTexture.SampleLevel(SourceTextureSampler, position / textureSize, 0.0);
        }
    }
    value /= float(count.x * count.y);

    float2 shown = range;
    if (isFitting != 0) shown = RangeTexture.Load(int3(0, 0, 0)).xy;

    float size = shown.y - shown.x;
    if (abs(size) < 1e-6) size = 1e-6;
    value = (value - shown.x) / size;

    // 채널 하나만 볼 때는 회색으로 보인다
    const bool isSingle = dot(channels, float4(1.0, 1.0, 1.0, 1.0)) < 1.5;
    const float gray = dot(value, channels);
    output.color = float4(isSingle ? float3(gray, gray, gray) : value.rgb, 1.0);
    return output;
}
