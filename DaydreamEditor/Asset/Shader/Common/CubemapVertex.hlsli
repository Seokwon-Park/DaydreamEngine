#pragma once

#include "Camera.hlsli"

// 카메라를 감싸는 큐브. 깊이가 항상 가장 멀다
struct VSInput
{
    float3 position : POSITION;
};

struct VSOutput
{
    float4 position : SV_Position;
    float3 worldPosition : POSITION;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output = (VSOutput) 0;
    output.position = mul(float4(input.position, 1.0f), viewProjection).xyww;
    output.worldPosition = input.position;

    return output;
}
