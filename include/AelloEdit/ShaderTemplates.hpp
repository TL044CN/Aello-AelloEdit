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

/// @brief A minimal-but-complete lit vertex shader, mesh-layout-compatible
///        (position/normal/uv/tangent/arrayLayer, matching IMeshAsset's own
///        flat vertex format) and binding-compatible with ceStarterFragmentShader
///        below - a verbatim copy of AelloTest/shaders/lit_vert.hlsl, the
///        engine's own proven-working "basic lit" vertex shader, embedded here
///        so a brand-new AelloEdit project (with no shader sources of its own
///        yet) can still generate something that actually compiles and renders,
///        rather than a from-scratch minimal shader that risks getting the
///        engine's set/binding layout conventions wrong.
inline constexpr std::string_view ceStarterVertexShader = R"HLSL(struct VSInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float3 tangent : TANGENT;
    nointerpolation uint arrayLayer : TEXCOORD1;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float3 worldPos : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float3 tangent : TEXCOORD3;
    [[vk::location(4)]] nointerpolation uint arrayLayer : TEXCOORD4;
};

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
    return output;
}
)HLSL";

/// @brief The matching fragment shader for ceStarterVertexShader above - a
///        verbatim copy of AelloTest/shaders/lit_frag.hlsl (basic Blinn-Phong,
///        AlbedoMap/EmissiveMap texture bindings, full LightBuffer loop)
inline constexpr std::string_view ceStarterFragmentShader = R"HLSL(struct PSInput
{
    float4 position : SV_POSITION;
    float3 worldPos : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
};

#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

#define AELLO_LIGHTBUFFER_STRUCTURED
#include "Engine/Light.hlsli"

#include "Engine/PerMaterial.hlsli"

[[vk::push_constant]]
cbuffer PerDrawConstants
{
    #include "Engine/PerObject.hlsli"
    #include "Engine/PerMaterialIndex.hlsli"
};

[[vk::binding(0, 1)]] Texture2D AlbedoMap : register(t0);
[[vk::binding(0, 1)]] SamplerState AlbedoMapSampler : register(s0);

[[vk::binding(1, 1)]] Texture2D EmissiveMap : register(t1);
[[vk::binding(1, 1)]] SamplerState EmissiveMapSampler : register(s1);

static const float kSpecularPower = 32.0;

float4 main(PSInput input) : SV_TARGET
{
    Material material = MaterialBuffer[materialIndex];
    float roughness = material.roughnessMetallicPad.x;

    float3 normal = normalize(input.normal);
    float3 viewDir = normalize(cross(cameraRight, cameraUp));

    float3 baseColor = material.albedo.rgb * AlbedoMap.Sample(AlbedoMapSampler, input.uv).rgb;
    float3 result = baseColor * 0.2; // ambient

    for (uint i = 0; i < lightCount; ++i) {
        Light light = LightBuffer[i];
        uint lightType = uint(light.positionOrDirection.w);

        float3 lightDir;
        float attenuation = 1.0;

        if (lightType == AELLO_LIGHT_TYPE_DIRECTIONAL) {
            lightDir = normalize(-light.positionOrDirection.xyz);
        } else {
            float3 toLight = light.positionOrDirection.xyz - input.worldPos;
            float dist = length(toLight);
            lightDir = toLight / max(dist, 0.0001);
            attenuation = max(1.0 - dist / max(light.radius, 0.0001), 0.0);
            attenuation *= attenuation;

            if (lightType == AELLO_LIGHT_TYPE_SPOT) {
                float3 spotDir = normalize(light.spotDirectionAndCones.xyz);
                float cosAngle = dot(-lightDir, spotDir);
                float outerCos = light.spotDirectionAndCones.w;
                float innerCos = light.innerCosOrPad;
                attenuation *= saturate((cosAngle - outerCos) / max(innerCos - outerCos, 0.0001));
            }
        }

        float diffuse = max(dot(normal, lightDir), 0.0);
        float3 halfVec = normalize(lightDir + viewDir);
        float specular = pow(max(dot(normal, halfVec), 0.0), kSpecularPower) * (1.0 - roughness);

        result += baseColor * light.color.rgb * light.intensity * diffuse * attenuation;
        result += light.color.rgb * light.intensity * specular * attenuation;
    }

    result += material.emissivePad.xyz * EmissiveMap.Sample(EmissiveMapSampler, input.uv).rgb;

    return float4(result, material.albedo.a);
}
)HLSL";

} // namespace Aello::Edit::ShaderTemplates
