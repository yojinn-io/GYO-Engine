// StandardMaterial with unlit on a target of linear light: the colour as it is; alpha straight.
#include "StandardUnlit.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float4 colour = StandardUnlitColour(input);
    return float4(colour.rgb, saturate(colour.a));
}
