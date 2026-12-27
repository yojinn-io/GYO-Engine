// The built-in screen texture material on a linear target (a Hdr camera's picture), fragment stage: screen_texture.frag's
// texel and colour, each as linear light (LinearColour.hlsli), alpha straight.
#include "ScreenTexture.hlsli"
#include "LinearColour.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    return LinearTimes(ScreenTexel(input), input.color);
}
