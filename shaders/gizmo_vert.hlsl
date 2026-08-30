struct VSInput {
    float3 position : POSITION;
    float3 color : COLOR0;
};

struct VSOutput {
    float4 position : SV_POSITION;
    float3 color : TEXCOORD0;
};

#include "Engine/PerFrame.hlsli"

[[vk::push_constant]]
cbuffer PerDrawConstants {
    #include "Engine/PerObject.hlsli"
};

VSOutput main(VSInput input) {
    VSOutput output;
    float3 worldPos = mul(worldMatrix, float4(input.position, 1.0)).xyz;
    output.position = mul(proj, mul(view, float4(worldPos, 1.0)));
    output.color = input.color;
    return output;
}
