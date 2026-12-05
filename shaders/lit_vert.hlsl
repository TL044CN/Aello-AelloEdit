// Standard engine PBR vertex shader - mesh vertex layout
// (position/normal/uv/tangent/arrayLayer) plus an optional per-vertex COLOR
// tint (RSprite writes it; RMesh writes white; anything that writes neither
// leaves it zero, which Pbr_frag.hlsl treats as "untinted").

struct VSInput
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
    [[vk::location(5)]] float3 color : TEXCOORD5;
};

// Both PerFrame defines match Pbr_frag.hlsl so the shared CameraBuffer (set 0,
// binding 0) has an identical layout across the two stages.
#define AELLO_PERFRAME_HAS_CAMERA_POS
#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

// The cbuffer form (not the struct-instance form Pbr_frag.hlsl uses): a vertex
// shader with no bindless shadow arrays is compiled with glslc, which mangles
// [[vk::push_constant]] on a struct instance into a set=0,binding=0 descriptor
// that collides with CameraBuffer. Both forms produce the same push-constant
// block layout (worldMatrix @ 0, materialIndex @ 64), so the two stages match.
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
    output.color = input.color;
    return output;
}
