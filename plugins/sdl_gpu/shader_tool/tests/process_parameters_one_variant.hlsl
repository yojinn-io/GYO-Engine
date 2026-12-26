// A game's material shader whose encoded variant declares parameters and whose linear one declares none: one
// material's parameter bytes would go to one variant and not the other, so the tool refuses it.
#include "Mesh3D.hlsli"

#if !GYO_TARGET_LINEAR
cbuffer Parameters : register(b0, space3)
{
    float4 colour;
};
#endif

float4 main(Mesh3DVarying input) : SV_Target0
{
#if GYO_TARGET_LINEAR
    return input.color;
#else
    return colour;
#endif
}
