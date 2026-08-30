/**
 * @file ShaderTemplates.hpp
 * @author Shodan
 * @brief Starter HLSL source for a freshly-created vertex/fragment shader
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <string_view>

namespace Aello::Edit::ShaderTemplates {

/// @brief A verbatim copy of the engine's standard PBR vertex shader
///        (AelloEngine/shaders/Engine/Pbr_vert.hlsl), embedded so a brand-new
///        AelloEdit project (with no shader sources of its own yet) can still
///        generate a material that compiles and renders. Mesh vertex layout
///        (position/normal/uv/tangent/arrayLayer) plus a per-vertex COLOR tint.
inline constexpr std::string_view ceStarterVertexShader = R"HLSL(struct VSInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD0;
    [[vk::location(3)]] float3 tangent : TANGENT;
    [[vk::location(4)]] nointerpolation uint arrayLayer : TEXCOORD1;
    [[vk::location(5)]] float3 color : COLOR;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    [[vk::location(0)]] float3 worldPos : TEXCOORD0;
    [[vk::location(1)]] float3 normal : TEXCOORD1;
    [[vk::location(2)]] float2 uv : TEXCOORD2;
    [[vk::location(3)]] float3 tangent : TEXCOORD3;
    [[vk::location(4)]] nointerpolation uint arrayLayer : TEXCOORD4;
    [[vk::location(5)]] float3 color : TEXCOORD5;
};

#define AELLO_PERFRAME_HAS_CAMERA_POS
#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

[[vk::push_constant]]
cbuffer PerDrawConstants
{
    #include "Engine/PerObject.hlsli"
    #include "Engine/PerMaterialIndex.hlsli"
};

VSOutput main(VSInput input)
{
    VSOutput output;
    float3 worldPos = mul(worldMatrix, float4(input.position, 1.0)).xyz;
    output.position = mul(proj, mul(view, float4(worldPos, 1.0)));
    output.worldPos = worldPos;
    output.normal = normalize(mul((float3x3)worldMatrix, input.normal));
    output.uv = input.uv;
    output.tangent = normalize(mul((float3x3)worldMatrix, input.tangent));
    output.arrayLayer = input.arrayLayer;
    output.color = input.color;
    return output;
}
)HLSL";

/// @brief A verbatim copy of the engine's standard PBR fragment shader
///        (AelloEngine/shaders/Engine/Pbr_frag.hlsl) - metallic/roughness
///        Cook-Torrance, tangent-space normal mapping, set=1 bindings
///        AlbedoMap/NormalMap/RoughnessMap/MetallicMap/AOMap/EmissiveMap.
inline constexpr std::string_view ceStarterFragmentShader = R"HLSL(struct PSInput
{
    float4 position : SV_POSITION;
    [[vk::location(0)]] float3 worldPos : TEXCOORD0;
    [[vk::location(1)]] float3 normal : TEXCOORD1;
    [[vk::location(2)]] float2 uv : TEXCOORD2;
    [[vk::location(3)]] float3 tangent : TEXCOORD3;
    [[vk::location(5)]] float3 color : TEXCOORD5;
};

#define AELLO_PERFRAME_HAS_CAMERA_POS
#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

#define AELLO_LIGHTBUFFER_STRUCTURED
#define AELLO_LIGHTBUFFER_HAS_SHADOW_ARRAYS
#include "Engine/Light.hlsli"

#include "Engine/PerMaterial.hlsli"

struct PerDrawConstants
{
    #include "Engine/PerObject.hlsli"
    #include "Engine/PerMaterialIndex.hlsli"
};
[[vk::push_constant]] PerDrawConstants pushConstants;

[[vk::binding(0, 1)]] Texture2D AlbedoMap : register(t0);
[[vk::binding(0, 1)]] SamplerState AlbedoMapSampler : register(s0);

[[vk::binding(1, 1)]] Texture2D NormalMap : register(t1);
[[vk::binding(1, 1)]] SamplerState NormalMapSampler : register(s1);

[[vk::binding(2, 1)]] Texture2D RoughnessMap : register(t2);
[[vk::binding(2, 1)]] SamplerState RoughnessMapSampler : register(s2);

[[vk::binding(3, 1)]] Texture2D MetallicMap : register(t3);
[[vk::binding(3, 1)]] SamplerState MetallicMapSampler : register(s3);

[[vk::binding(4, 1)]] Texture2D AOMap : register(t4);
[[vk::binding(4, 1)]] SamplerState AOMapSampler : register(s4);

[[vk::binding(5, 1)]] Texture2D EmissiveMap : register(t5);
[[vk::binding(5, 1)]] SamplerState EmissiveMapSampler : register(s5);

static const float kPi = 3.14159265359;
static const float kAmbient = 0.06;

float3 tangentSpaceNormal(float3 worldNormal, float3 worldTangent, float2 uv)
{
    float3 n = normalize(worldNormal);
    float3 t = worldTangent - n * dot(worldTangent, n);
    float tangentLength = length(t);
    if (tangentLength < 1e-4) {
        return n;
    }
    t /= tangentLength;
    float3 b = cross(n, t);
    float3 sampled = NormalMap.Sample(NormalMapSampler, uv).xyz * 2.0 - 1.0;
    return normalize(sampled.x * t + sampled.y * b + sampled.z * n);
}

float distributionGGX(float ndoth, float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;
    float d = ndoth * ndoth * (a2 - 1.0) + 1.0;
    return a2 / max(kPi * d * d, 1e-5);
}

float geometrySchlickGGX(float ndotx, float roughness)
{
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return ndotx / (ndotx * (1.0 - k) + k);
}

float3 fresnelSchlick(float cosTheta, float3 f0)
{
    return f0 + (1.0 - f0) * pow(saturate(1.0 - cosTheta), 5.0);
}

float4 main(PSInput input) : SV_TARGET
{
    Material material = MaterialBuffer[pushConstants.materialIndex];

    float3 tint = (dot(input.color, input.color) < 1e-4) ? float3(1.0, 1.0, 1.0) : input.color;

    float4 albedoSample = AlbedoMap.Sample(AlbedoMapSampler, input.uv);
    float3 albedo = material.albedo.rgb * albedoSample.rgb * tint;
    float alpha = material.albedo.a * albedoSample.a;

    float roughness =
        clamp(material.roughnessMetallicPad.x * RoughnessMap.Sample(RoughnessMapSampler, input.uv).r, 0.04, 1.0);
    float metallic = saturate(material.roughnessMetallicPad.y * MetallicMap.Sample(MetallicMapSampler, input.uv).r);
    float ao = AOMap.Sample(AOMapSampler, input.uv).r;

    float3 normal = tangentSpaceNormal(input.normal, input.tangent, input.uv);
    float3 viewDir = normalize(cameraPos - input.worldPos);
    float ndotv = max(dot(normal, viewDir), 1e-4);

    float3 f0 = lerp(float3(0.04, 0.04, 0.04), albedo, metallic);

    float3 lit = float3(0.0, 0.0, 0.0);
    for (uint i = 0; i < lightCount; ++i) {
        Light light = LightBuffer[i];
        uint lightType = uint(light.positionOrDirection.w);

        float3 lightDir;
        float attenuation = 1.0;
        float shadow = 1.0;

        if (lightType == AELLO_LIGHT_TYPE_DIRECTIONAL) {
            lightDir = normalize(-light.positionOrDirection.xyz);
            shadow = sample2DShadow(light.shadowIndex, input.worldPos, normal, lightDir);
        } else {
            float3 toLight = light.positionOrDirection.xyz - input.worldPos;
            float dist = length(toLight);
            lightDir = toLight / max(dist, 1e-4);
            attenuation = max(1.0 - dist / max(light.radius, 1e-4), 0.0);
            attenuation *= attenuation;

            if (lightType == AELLO_LIGHT_TYPE_SPOT) {
                float3 spotDir = normalize(light.spotDirectionAndCones.xyz);
                float cosAngle = dot(-lightDir, spotDir);
                float outerCos = light.spotDirectionAndCones.w;
                float innerCos = light.innerCosOrPad;
                attenuation *= saturate((cosAngle - outerCos) / max(innerCos - outerCos, 1e-4));
                shadow = sample2DShadow(light.shadowIndex, input.worldPos, normal, lightDir);
            } else {
                shadow = sampleCubeShadow(light.shadowIndex, input.worldPos, light.positionOrDirection.xyz, normal);
            }
        }

        float3 halfVec = normalize(lightDir + viewDir);
        float ndotl = max(dot(normal, lightDir), 0.0);
        float ndoth = max(dot(normal, halfVec), 0.0);
        float vdoth = max(dot(viewDir, halfVec), 0.0);

        float d = distributionGGX(ndoth, roughness);
        float g = geometrySchlickGGX(ndotv, roughness) * geometrySchlickGGX(ndotl, roughness);
        float3 fresnel = fresnelSchlick(vdoth, f0);

        float3 specular = (d * g * fresnel) / max(4.0 * ndotv * ndotl, 1e-4);
        float3 diffuseWeight = (float3(1.0, 1.0, 1.0) - fresnel) * (1.0 - metallic);
        float3 radiance = light.color.rgb * light.intensity * attenuation;

        lit += (diffuseWeight * albedo / kPi + specular) * radiance * ndotl * shadow;
    }

    float3 ambient = albedo * ao * kAmbient;
    float3 emissive = material.emissivePad.xyz * EmissiveMap.Sample(EmissiveMapSampler, input.uv).rgb;

    return float4(ambient + lit + emissive, alpha);
}
)HLSL";

} // namespace Aello::Edit::ShaderTemplates
