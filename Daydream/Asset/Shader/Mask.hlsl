#include "Common/Camera.hlsli"
#include "Common/World.hlsli"

struct VSInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float3 tangent : TANGENT;
    float2 uv : TEXCOORD0;
};

struct VSOutput
{
    float4 position : SV_Position;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output = (VSOutput) 0;
    
    float4 position = float4(input.position, 1.0f);
    position = mul(position, world);
    float3 dummy = input.normal - input.normal + input.tangent - input.tangent + float3(input.uv - input.uv, 0.0f);
    float4 dummyy = float4(dummy, 0.0f);
    output.position = mul(position, viewProjection) + dummyy - dummyy;
    
    return output;
}

struct PSOutput
{
    uint color : SV_Target0;
};

PSOutput PSMain(VSOutput input)
{
    PSOutput output = (PSOutput) 0;
    
    output.color = 1;
    
    return output;
}
