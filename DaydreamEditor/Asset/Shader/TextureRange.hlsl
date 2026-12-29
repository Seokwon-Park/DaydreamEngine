#include "Common/TexturePreview.hlsli"

// 1x1 텍스처에 원본의 가장 작은 값과 가장 큰 값을 적는다
struct PSOutput
{
    float4 range : SV_Target0;
};

PSOutput PSMain(VSOutput input)
{
    PSOutput output = (PSOutput) 0;

    // uv를 전혀 안 쓰면 입력에서 빠져서, DX11에서 SV_Position의 자리가 정점 셰이더의 출력과 어긋난다
    const float2 dummy = input.uv - input.uv;

    // 모든 픽셀을 읽지 않고 고르게 골라 읽는다
    static const uint SampleCount = 64;
    float low = 1e30;
    float high = -1e30;
    for (uint y = 0; y < SampleCount; ++y)
    {
        for (uint x = 0; x < SampleCount; ++x)
        {
            const float2 position = (float2(x, y) + 0.5 + dummy) / float(SampleCount) * drawSize;
            const float4 value = SourceTexture.Load(int3(position, 0));
            for (uint channel = 0; channel < 4; ++channel)
            {
                if (channels[channel] < 0.5) continue;
                if (isDepth != 0 && value[channel] >= 1.0) continue;
                low = min(low, value[channel]);
                high = max(high, value[channel]);
            }
        }
    }

    if (low > high) // 아무것도 그리지 않았다
    {
        low = 0.0;
        high = 1.0;
    }
    output.range = float4(low, high, 0.0, 1.0);
    return output;
}
