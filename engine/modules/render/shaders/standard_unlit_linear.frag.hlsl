// StandardMaterial with unlit on a target of linear light: the colour with the camera's fog (fogEnabled) as it is;
// alpha straight.
#include "StandardUnlit.hlsli"
#include "Fog.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    float4 colour = StandardUnlitColour(input);
    if (flags.w > 0.5f)
    {
        colour = ApplyFog(colour, input.worldPosition);
    }
    return float4(colour.rgb, saturate(colour.a));
}
