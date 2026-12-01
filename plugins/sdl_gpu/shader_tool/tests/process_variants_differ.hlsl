// A game's material shader whose two variants lay out their parameters differently (the linear one has a member more):
// one material's parameter bytes could not go to both, so the tool refuses it.
#include "Mesh3D.hlsli"

cbuffer Parameters : register(b0, space3)
{
    float4 colour;
#if GYO_TARGET_LINEAR
    float4 extra;
#endif
};

float4 main(Mesh3DVarying input) : SV_Target0
{
#if GYO_TARGET_LINEAR
    return colour + extra;
#else
    return colour;
#endif
}
