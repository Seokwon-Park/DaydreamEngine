#include "Common/Lighting.hlsli"

struct PSInput
{
    float4 position : SV_Position;
    float3 worldPosition : POSITION;
    float3 normal : NORMAL;
    float3 tangent : TANGENT;
    float2 uv : TEXCOORD0;
};
    
struct PSOutput
{
    float4 color : SV_Target0;
};

cbuffer Material : register(b3)
{
    uint useAlbedoMap;
    uint useNormalMap;
    uint useAOMap;
    uint useMetallicMap;
    uint useRoughnessMap;
    float exposure;
    float gamma;
    float roughnessMat;
    float3 albedoMat; // baseColor
    float metallicMat;
}

[[vk::combinedImageSampler]][[vk::binding(4, 0)]]
Texture2D AlbedoTexture : register(t0);
[[vk::combinedImageSampler]][[vk::binding(4, 0)]]
SamplerState AlbedoTextureSampler : register(s0);

[[vk::combinedImageSampler]][[vk::binding(5, 0)]]
Texture2D NormalTexture : register(t1);
[[vk::combinedImageSampler]][[vk::binding(5, 0)]]
SamplerState NormalTextureSampler : register(s1);

[[vk::combinedImageSampler]][[vk::binding(6, 0)]]
Texture2D RoughnessTexture : register(t2);
[[vk::combinedImageSampler]][[vk::binding(6, 0)]]
SamplerState RoughnessTextureSampler : register(s2);

[[vk::combinedImageSampler]][[vk::binding(7, 0)]]
Texture2D MetallicTexture : register(t3);
[[vk::combinedImageSampler]][[vk::binding(7, 0)]]
SamplerState MetallicTextureSampler : register(s3);

[[vk::combinedImageSampler]][[vk::binding(8, 0)]]
Texture2D AOTexture : register(t4);
[[vk::combinedImageSampler]][[vk::binding(8, 0)]]
SamplerState AOTextureSampler : register(s4);

[[vk::combinedImageSampler]][[vk::binding(9, 0)]]
TextureCube IrradianceTexture : register(t5);
[[vk::combinedImageSampler]][[vk::binding(9, 0)]]
SamplerState IrradianceTextureSampler : register(s5);

[[vk::combinedImageSampler]][[vk::binding(10, 0)]]
TextureCube Prefilter : register(t6);
[[vk::combinedImageSampler]][[vk::binding(10, 0)]]
SamplerState PrefilterSampler : register(s6);

[[vk::combinedImageSampler]][[vk::binding(11, 0)]]
Texture2D BRDFLUT : register(t7);
[[vk::combinedImageSampler]][[vk::binding(11, 0)]]
SamplerState BRDFLUTSampler : register(s7);

PSOutput PSMain(PSInput input)
{
    PSOutput output = (PSOutput) 0;
    
 // --- 1. 재질(Material) 속성 정의 (텍스처에서 읽어오도록 수정) ---
    float3 albedo = albedoMat;
    float3 normal = input.normal;
    float metallic = metallicMat;
    float roughness = roughnessMat;
    float ao = 1.0f;
    if (useAlbedoMap)
    {
        albedo = AlbedoTexture.Sample(AlbedoTextureSampler, input.uv).rgb;
    }
    if (useNormalMap)
    {
        normal = NormalTexture.Sample(NormalTextureSampler, input.uv).rgb * 2.0 - 1.0;
    }
    
    //float3 albedo = 1.0f;
    if (useMetallicMap)
    {
        metallic = MetallicTexture.Sample(MetallicTextureSampler, input.uv).b;
    }
    //float metallic= 0.0f;
    if (useRoughnessMap)
    {
        roughness = RoughnessTexture.Sample(RoughnessTextureSampler, input.uv).g;
    }
    //float roughness = 1.0f;
    if (useAOMap)
    {
        ao = AOTexture.Sample(AOTextureSampler, input.uv).r;
    }
    //float ao = 0;

    if (AlbedoTexture.Sample(AlbedoTextureSampler, input.uv).a < 0.2f)
    {
        clip(-1);
    }
    
    // --- 2. 법선(Normal) 계산 (노멀 맵핑) ---
    float3 N = normalize(input.normal);
    float3 T = normalize(input.tangent - dot(input.tangent, N) * N);
    float3 B = cross(N, T);
    float3x3 TBN = float3x3(T, B, N);
    
    N = normalize(mul(normal, TBN));

    // --- 3. 기본 벡터 및 F0 계산 ---
    float3 V = normalize(eyePosition - input.worldPosition); // View direction
    float3 R = reflect(-V, N); // Reflection vector for IBL

    float3 F0 = lerp(float3(0.04, 0.04, 0.04), albedo, metallic);

    // --- 4. 직접 조명(Direct Lighting) 계산 ---
    float3 Lo = float3(0.0, 0.0, 0.0); // Outgoing Radiance
    uint i;
    for (i = 0; i < dirLightCount; ++i)
    {
        Lo += ComputePBRDirectionalLight(dirLights[i], V, N, F0, albedo, metallic, roughness);
    }
    for (i = 0; i < pointLightCount; ++i)
    {
        Lo += ComputePBRPointLight(pointLights[i], input.worldPosition, V, N, F0, albedo, metallic, roughness);
    }
    for (i = 0; i < spotLightCount; ++i)
    {
        Lo += ComputePBRSpotLight(spotLights[i], input.worldPosition, V, N, F0, albedo, metallic, roughness);
    }

    // --- 5. 간접 조명(Indirect/Ambient Lighting) - IBL 계산 ---
    float3 F_ibl = FresnelSchlickRoughness(max(dot(N, V), 0.0), F0, roughness);
    float3 kS_ibl = F_ibl;
    float3 kD_ibl = 1.0 - kS_ibl;
    kD_ibl *= 1.0 - metallic;
    
    float3 irradiance = IrradianceTexture.Sample(IrradianceTextureSampler, N).rgb;
    float3 diffuseIBL = (irradiance * albedo) / PI;
    
    uint width;
    uint height;
    uint maxMipLevel;
    Prefilter.GetDimensions(0, width, height, maxMipLevel);
    
    const float MAX_REFLECTION_LOD = maxMipLevel;
    float3 prefilteredColor = Prefilter.SampleLevel(PrefilterSampler, R, roughness * MAX_REFLECTION_LOD).rgb;
    //float3 prefilteredColor = Prefilter.Sample(PrefilterSampler, R).rgb;
    float2 brdf = BRDFLUT.Sample(BRDFLUTSampler, float2(max(dot(N, V), 0.0), roughness)).rg;
    float3 specularIBL = prefilteredColor * (F_ibl * brdf.x + brdf.y);
    
    float3 ambient = (kD_ibl * diffuseIBL + specularIBL) * ao;
    
    // --- 6. 최종 색상 조합 ---
    float3 color = Lo + ambient;
    //color = diffuseIBL * albedo;

    // --- 7. 후처리: HDR 톤 매핑 및 감마 보정 ---
    color = color / (color + float3(1.0, 1.0, 1.0)); // Reinhard Tonemapping
    color = color * exposure;
    color = pow(color, float3(1.0 / gamma, 1.0 / gamma, 1.0 / gamma)); // Gamma Correction

    output.color = float4(color, 1.0);
    //float3 x = normalTex - normalTex + irradiance - irradiance + prefilteredColor - prefilteredColor + float3(brdf - brdf, 0.0);

    //output.color = float4(Lo, 1.0f) + float4(albedo, 1.0) + float4(x, 1.0) + float4(metallic - metallic + roughness - roughness + ao - ao, 0.0, 0.0, 1.0) + float4(x, 1.0);
    return output;
}