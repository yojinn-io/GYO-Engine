// The built-in screen texture material, fragment stage: unlit, the texel at this pixel (ScreenTexture.hlsli) times the
// instance's colour, alpha straight.
#include "ScreenTexture.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    return ScreenTexel(input) * input.color;
}
