#pragma once

#include "FullscreenVertex.hlsli"

// RenderGraphPreview.cpp의 PreviewConstants와 같다
cbuffer Preview : register(b0)
{
    float4 channels;   // 볼 채널은 1, 나머지는 0
    float2 drawSize;   // 원본에서 그려진 크기. 텍스처는 이보다 클 수 있다
    float2 range;      // 검은색과 흰색으로 보일 값
    uint isFitting;    // 1이면 range 대신 RangeTexture를 쓴다
    uint isDepth;      // 1이면 아무것도 그리지 않은 자리(1.0)를 빼고 범위를 정한다
};

[[vk::combinedImageSampler]][[vk::binding(1, 0)]]
Texture2D SourceTexture : register(t0);
[[vk::combinedImageSampler]][[vk::binding(1, 0)]]
SamplerState SourceTextureSampler : register(s0);
