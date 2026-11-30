// StandardMaterial with unlit on a target of bytes: the linear colour sRGB-encoded; alpha straight.
#include "StandardUnlit.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float4 colour = StandardUnlitColour(input);
    return float4(LinearToSrgb(colour.rgb), saturate(colour.a));
}
