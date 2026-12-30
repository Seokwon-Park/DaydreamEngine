#include "Common/ViewportLines.hlsli"

// 원점을 지나 양쪽으로 끝없이 이어지는 월드의 X, Y, Z축

static const float LineWidth = 2.0;   // 픽셀
static const float LineAlpha = 0.9;
// 기즈모의 축과 같은 색
static const float3 AxisXColor = float3(0.894, 0.290, 0.290);
static const float3 AxisYColor = float3(0.478, 0.769, 0.282);
static const float3 AxisZColor = float3(0.290, 0.525, 0.925);

struct AxisPixel
{
    float alpha;       // 0이면 이 픽셀에 축이 없다
    float viewDepth;
};

AxisPixel GetAxis(float3 eye, float3 ray, float3 axis)
{
    // 카메라와 축을 지나는 평면이 화면에서 축이 보이는 선이다. 평면에서 벗어난 정도를 픽셀 수로 바꾼다
    float3 normal = cross(eye, axis);
    float side = dot(ray, normal);
    float pixels = abs(side) / max(length(float2(ddx(side), ddy(side))), 1e-20);

    // 축에서 가장 가까운 시선 위의 점. 축 방향을 뺀 평면에서 구한다
    float3 flatEye = eye - axis * dot(eye, axis);
    float3 flatRay = ray - axis * dot(ray, axis);
    float viewDepth = -dot(flatEye, flatRay) / dot(flatRay, flatRay);

    // 카메라가 축 위에 있으면 축이 점으로 보이므로 그리지 않는다
    bool isVisible = dot(normal, normal) > 1e-6 && IsVisible(viewDepth);
    float fade = saturate(1.0 - length(ray) * viewDepth / FadeDistance);

    AxisPixel pixel;
    pixel.alpha = isVisible ? saturate(LineWidth * 0.5 + 0.5 - pixels) * LineAlpha * fade : 0.0;
    pixel.viewDepth = viewDepth;
    return pixel;
}

PSOutput PSMain(VSOutput input)
{
    PSOutput output = (PSOutput) 0;

    float3 eye = GetEyePosition();
    float3 ray = GetViewRay(input.uv);
    AxisPixel x = GetAxis(eye, ray, float3(1.0, 0.0, 0.0));
    AxisPixel y = GetAxis(eye, ray, float3(0.0, 1.0, 0.0));
    AxisPixel z = GetAxis(eye, ray, float3(0.0, 0.0, 1.0));

    // 축끼리는 원점에서만 겹치므로 가장 진한 것 하나만 그린다
    AxisPixel pixel = x;
    float3 color = AxisXColor;
    if (y.alpha > pixel.alpha)
    {
        pixel = y;
        color = AxisYColor;
    }
    if (z.alpha > pixel.alpha)
    {
        pixel = z;
        color = AxisZColor;
    }
    if (pixel.alpha <= 0.0)
    {
        discard;
    }

    output.color = float4(color, pixel.alpha);
    output.depth = GetBiasedDepth(pixel.viewDepth);
    return output;
}
