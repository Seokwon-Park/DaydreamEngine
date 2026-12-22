#include "Common/Sampling.hlsli"

struct PSInput
{
    float4 position : SV_Position;
    float3 worldPosition : POSITION;
};

struct PSOutput
{
    float4 color : SV_Target0;
};

[[vk::combinedImageSampler]][[vk::binding(1)]]
TextureCube TextureCubemap : register(t0);
[[vk::combinedImageSampler]][[vk::binding(1)]]
SamplerState TextureCubemapSampler : register(s0);

PSOutput PSMain(PSInput input)
{
    PSOutput output = (PSOutput) 0;

    float3 N = normalize(input.worldPosition);
    float3 irradiance = float3(0.0f, 0.0f, 0.0f);
    
    const uint numSamples = 4096;
    
    uint width;
    uint height;
    uint maxMipLevel;
    TextureCubemap.GetDimensions(0, width, height, maxMipLevel);
       
    for (uint i = 0u; i < numSamples; ++i)
    {
        float2 xi = Hammersley(i, numSamples);
        float3 h = ImportanceSampleGGX(xi, N, 1.0); // 확산광은 가장 거친 상태로 샘플링
        
        // 직접 샘플링. L = 2 * dot(N, h) * h - N; 이지만,
        // 확산 반사의 경우 샘플 방향 자체가 조명 방향 L이 됨
        float3 L = normalize(h);

        float ndotl = max(dot(N, L), 0.0);
        if (ndotl > 0.0)
        {
            // 1. PDF (확률 밀도 함수) 계산
            // ImportanceSampleGGX(roughness=1.0)은 코사인 가중 샘플링의 근사치이므로
            // 코사인 가중 샘플링의 PDF인 (NdotL / PI)를 사용합니다.
            float pdf = max(ndotl, 0.0001) / PI; // 0으로 나누는 것 방지

            // 2. Mip 0 텍셀의 솔리드 앵글 계산
            float solidAngleTexel = 4.0 * PI / (6.0 * float(width * width));

            // 3. 현재 샘플의 솔리드 앵글 계산
            float solidAngleSample = 1.0 / (float(numSamples) * pdf);

            // 4. 최종 LOD (Mip Level) 계산 (GPU Gems 3)
            // 샘플 영역(solidAngleSample)이 텍셀 영역(solidAngleTexel)보다
            // 훨씬 크면 (== 파이어플라이 후보) 높은 Mip 레벨을 사용
            float lod = 0.5 * log2(solidAngleSample / solidAngleTexel);
            lod = max(0.0, lod); // 음수 방지

            // 5. 계산된 lod를 사용해 샘플링
            irradiance += TextureCubemap.SampleLevel(TextureCubemapSampler, L, lod).rgb;
        }
    }
    irradiance = irradiance / float(numSamples) * PI;
    
    
    //float3 N = normalize(input.worldPosition);

    //float3 irradiance = 0.0f;
    
    //uint width;
    //uint height;
    //uint maxMipLevel;
    //TextureCubemap.GetDimensions(0, width, height, maxMipLevel);
    //// tangent space calculation from origin point
    //float3 up = float3(0.0, 1.0, 0.0);
    //float3 right = normalize(cross(up, N));
    //up = normalize(cross(N, right));
       
    //float sampleDelta = 0.025;
    //float nrSamples = 0.0f;
    //for (float phi = 0.0; phi < 2.0 * PI; phi += sampleDelta)
    //{
    //    for (float theta = 0.0; theta < 0.5 * PI; theta += sampleDelta)
    //    {
    //        // spherical to cartesian (in tangent space)
    //        float3 tangentSample = float3(sin(theta) * cos(phi), sin(theta) * sin(phi), cos(theta));
    //        // tangent space to world
    //        float3 sampleVec = tangentSample.x * right + tangentSample.y * up + tangentSample.z * N;

    //        irradiance += TextureCubemap.SampleLevel(TextureCubemapSampler, sampleVec, maxMipLevel/2.0f).rgb * cos(theta) * sin(theta);
    //        nrSamples++;
    //    }
    //}
    //irradiance = PI * irradiance * (1.0 / float(nrSamples));
    //irradiance = irradiance / (irradiance + float3(1.0f, 1.0f, 1.0f));
    
    output.color = float4(irradiance, 1.0);
    return output;
}