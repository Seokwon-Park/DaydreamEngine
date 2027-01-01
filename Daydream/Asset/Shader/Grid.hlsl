#include "Common/ViewportLines.hlsli"

// 높이 0인 바닥에 끝없이 이어지는 그리드

static const float MinCellPixels = 20.0;   // 칸이 이보다 좁게 보이면 10배 큰 칸으로 서서히 바꾼다
static const float GrazingFade = 30.0;     // 높이의 이 배수보다 멀면 서서히 흐려진다. 지평선 근처에 선이 몰리지 않게 한다

static const float3 LineColor = float3(0.7, 0.7, 0.7);
static const float MinorAlpha = 0.4;
static const float MajorAlpha = 0.8;

// 굵기가 1픽셀인 선이 픽셀을 덮는 정도
float GetLines(float2 position, float2 pixelSize, float cellSize)
{
    float2 distance = abs(frac(position / cellSize - 0.5) - 0.5) * cellSize;
    float2 coverage = saturate(1.0 - distance / pixelSize);
    return max(coverage.x, coverage.y);
}

PSOutput PSMain(VSOutput input)
{
    PSOutput output = (PSOutput) 0;

    float3 eye = GetEyePosition();
    float3 ray = GetViewRay(input.uv);
    float viewDepth = -eye.y / ray.y;

    float2 position = eye.xz + ray.xz * viewDepth;
    float2 dx = ddx(position);
    float2 dy = ddy(position);

    if (!IsVisible(viewDepth))
    {
        discard;
    }

    float2 pixelSize = max(sqrt(dx * dx + dy * dy), 1e-6);   // 픽셀 하나가 덮는 바닥의 크기

    // 칸의 크기는 1, 10, 100...이다. 한 단계 넘어가는 동안 작은 칸은 사라지고 큰 칸은 작은 칸의 색이 된다
    float level = max(log10(max(pixelSize.x, pixelSize.y) * MinCellPixels), 0.0);
    float blend = frac(level);
    float cellSize = pow(10.0, floor(level));
    float alpha = GetLines(position, pixelSize, cellSize) * MinorAlpha * (1.0 - blend);
    alpha = max(alpha, GetLines(position, pixelSize, cellSize * 10.0) * lerp(MajorAlpha, MinorAlpha, blend));
    alpha = max(alpha, GetLines(position, pixelSize, cellSize * 100.0) * MajorAlpha);

    float distance = length(ray) * viewDepth;
    alpha *= saturate(1.0 - distance / FadeDistance) * saturate(abs(eye.y) / distance * GrazingFade);

    output.color = float4(LineColor, alpha);
    output.depth = GetBiasedDepth(viewDepth);
    return output;
}
