// A material's fragment shader of the tests standing for a reloaded game shader (sdl_gpu.game_shader, render-pipeline
// declaration 20, judgement G1): test_material_tint's ABI (one texture, one float4 tint at b0), the complement of what
// test_material_tint draws. Encoded variant only.
#include "Mesh3D.hlsli"

cbuffer Tint : register(b0, space3)
{
    float4 tint;
};

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float4 drawn = meshTexture.Sample(meshSampler, input.uv) * input.color * tint;
    return float4(1.0 - drawn.rgb, 1.0);
}
