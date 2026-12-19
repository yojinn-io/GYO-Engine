// A material's fragment shader of the tests (sdl_gpu.material, render-pipeline declarations 17 and 18): its one texture
// times the instance's colour times its parameters' one float4. Variant encoded (a target of bytes): bytes as they are.
// Variant linear (GYO_TARGET_LINEAR): the texel, the instance's colour and the tint (bytes, as the encoded variant takes
// them) each as linear light, multiplied; its parameters at b0, so the Engine's linear colour uniform is at b1
// (ShaderAbi.hpp, LinearColourSlotOf). Each variant's dithered one (the processor's, for a draw that crossfades) discards
// by the level of detail's dither first (sdl_gpu.lod_fade); the plain ones do not.
#include "Mesh3D.hlsli"

cbuffer Tint : register(b0, space3)
{
    float4 tint;
};

#if GYO_TARGET_LINEAR
#define GYO_LINEAR_COLOUR_REGISTER b1
#include "LinearColour.hlsli"
#endif

float4 main(Mesh3DVarying input) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
#if GYO_TARGET_LINEAR
    return LinearTexel(meshTexture.Sample(meshSampler, input.uv), 0) * LinearBytes(input.color) * LinearBytes(tint);
#else
    return meshTexture.Sample(meshSampler, input.uv) * input.color * tint;
#endif
}
