// A forward decal of a StandardMaterial on a target of linear light: standard_linear.frag's light at the decal's point
// and uv, its alpha the lesser of the material's and the decal's (standard_decal.frag).
#define GYO_FORWARD_DECAL 1
#include "StandardMaterial.hlsli"
#include "Fog.hlsli"
#include "ForwardDecal.hlsli"

float4 main(Mesh3DVarying input, bool isFront : SV_IsFrontFace) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    const ForwardDecalInfo decal = GetForwardDecalInfo(input, forwardDecal.x);
    input.worldPosition = decal.worldPosition;
    input.uv = decal.uv;
    float4 light = StandardMaterialLight(input, isFront);
    if (flags.w > 0.5f)
    {
        light = ApplyFog(light, input.worldPosition);
    }
    return float4(light.rgb, min(saturate(light.a), decal.alpha));
}
