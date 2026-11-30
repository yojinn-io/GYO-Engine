// test_material_tint's variant on a linear target: the texel, the instance's colour and the tint (bytes, as the
// variant of bytes takes them) each as linear light, multiplied. Its parameters at b0, so the Engine's linear colour
// uniform is at b1 (ShaderAbi.hpp, LinearColourSlotOf).
#define GYO_LINEAR_COLOUR_REGISTER b1
#include "Mesh3D.hlsli"
#include "LinearColour.hlsli"

cbuffer Tint : register(b0, space3)
{
    float4 tint;
};

float4 main(Mesh3DVarying input) : SV_Target0
{
    return LinearTexel(meshTexture.Sample(meshSampler, input.uv), 0) * LinearBytes(input.color) * LinearBytes(tint);
}
