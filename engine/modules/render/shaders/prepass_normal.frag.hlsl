// The normal prepass, fragment stage (C declaration 5.3 point 3; Prepass.hlsli's PrepassNormalOf).
#include "Prepass.hlsli"

float4 main(Mesh3DVarying input, bool front : SV_IsFrontFace) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    return PrepassNormalOf(input, front);
}
