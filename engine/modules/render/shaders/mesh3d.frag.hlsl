// The 3D pass, fragment stage: unlit, the texture times the instance's colour, alpha straight.
#include "Mesh3D.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    return meshTexture.Sample(meshSampler, input.uv) * input.color;
}
