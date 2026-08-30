struct PSInput {
    float4 position : SV_POSITION;
    float3 worldPos : TEXCOORD0;
};

// Procedural 1-world-unit gridlines in the XZ plane, anti-aliased via screen-space
// derivatives (fwidth) instead of a texture - distance to the nearest integer line,
// in pixels, thresholded to a thin AA'd line. ~10% opaque at line centers (90%
// transparent, per the editor's own "reference grid" convention), fully transparent
// everywhere else.
float4 main(PSInput input) : SV_TARGET {
    float2 coord = input.worldPos.xz;
    float2 derivative = fwidth(coord);
    float2 gridDist = abs(frac(coord - 0.5) - 0.5) / max(derivative, 0.0001);
    float lineDist = min(gridDist.x, gridDist.y);
    float alpha = 1.0 - saturate(lineDist);
    if (alpha < 0.02) discard;
    return float4(1.0, 1.0, 1.0, alpha * 0.1);
}
