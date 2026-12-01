// A game's material shader in a content root of the tests (sdl_gpu.shader_content): a catalog entry of type "shader".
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
#if GYO_TARGET_LINEAR
    return LinearTexel(meshTexture.Sample(meshSampler, input.uv), 0) * LinearBytes(tint);
#else
    return meshTexture.Sample(meshSampler, input.uv) * tint;
#endif
}
