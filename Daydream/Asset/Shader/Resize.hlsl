#include "Common/FullscreenVertex.hlsli"

struct PSOutput
{
    float4 color : SV_Target0;
};

[[vk::combinedImageSampler]][[vk::binding(0, 0)]]
Texture2D Texture : register(t0);
[[vk::combinedImageSampler]][[vk::binding(0, 0)]]
SamplerState TextureSampler : register(s0);

PSOutput PSMain(VSOutput input)
{
    PSOutput output = (PSOutput) 0;
    
    output.color = Texture.Sample(TextureSampler, input.uv);
    return output;
}
