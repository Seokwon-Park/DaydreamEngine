#pragma once

#include "Camera.hlsli"
#include "FullscreenVertex.hlsli"

// Grid.hlsl과 Axis.hlsl이 같이 쓰는 것. 둘 다 화면의 픽셀마다 시선이 선과 만나는 곳을 구해서 그린다

static const float FadeDistance = 800.0;   // 여기에서 완전히 사라진다. 카메라의 far 1000보다 가까워야 잘린 끝이 보이지 않는다
static const float DepthBias = 2e-7;       // 물체의 면과 겹치면 그 면이 보인다. 24비트 깊이의 3칸쯤이다

struct PSOutput
{
    float4 color : SV_Target0;
    float depth : SV_Depth;
};

float3 GetEyePosition()
{
    return -mul((float3x3) view, view[3].xyz);
}

// 깊이가 1만큼 늘 때 움직이는 양으로 만든 시선이다. 그래서 만나는 곳까지의 비율이 그대로 뷰 공간의 깊이다
float3 GetViewRay(float2 uv)
{
    float2 screen = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    return mul((float3x3) view, float3(screen.x / projection[0][0], screen.y / projection[1][1], 1.0));
}

float GetDepth(float viewDepth)
{
    return projection[2][2] + projection[3][2] / viewDepth;
}

// 카메라의 near와 far 사이에 있는지. 무한대나 NaN이면 false다
bool IsVisible(float viewDepth)
{
    float depth = GetDepth(viewDepth);
    return viewDepth > 0.0 && depth >= 0.0 && depth < 1.0;
}

float GetBiasedDepth(float viewDepth)
{
    return min(GetDepth(viewDepth) + DepthBias, 1.0);
}
