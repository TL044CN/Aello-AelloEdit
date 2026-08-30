struct PSInput {
    float4 position : SV_POSITION;
    float3 color : TEXCOORD0;
};

// Flat, unlit - just shows each face's own baked-in axis color (see
// GizmoCubeRenderable.cpp's per-face color convention).
float4 main(PSInput input) : SV_TARGET {
    return float4(input.color, 1.0);
}
