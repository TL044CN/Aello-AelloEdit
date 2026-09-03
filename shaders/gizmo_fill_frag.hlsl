struct PSInput {
    float4 position : SV_POSITION;
    float3 color : TEXCOORD0;
};

// Translucent unlit fill for the selection-highlighted gizmo volume (a camera's
// frustum / orthographic box). Alpha-blended - see SceneViewportLayer's camera
// gizmo fill pipeline.
float4 main(PSInput input) : SV_TARGET {
    return float4(input.color, 0.16);
}
