// A game's material shader for the tool's own tests (sdl_gpu.shader_tool.process_*): one source, two variants.
#include "Mesh3D.hlsli"

cbuffer Parameters : register(b0, space3)
{
    float4 colour;
    float time;
};

#if GYO_TARGET_LINEAR
#define GYO_LINEAR_COLOUR_REGISTER b1
#include "LinearColour.hlsli"
#endif

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float4 c = meshTexture.Sample(meshSampler, input.uv) * colour * time;
#if GYO_TARGET_LINEAR
    return LinearTexel(c, 0);
#else
    return c;
#endif
}
