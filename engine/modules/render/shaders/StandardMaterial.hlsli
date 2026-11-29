#ifndef GYO_RENDER_STANDARD_MATERIAL_INCLUDED
#define GYO_RENDER_STANDARD_MATERIAL_INCLUDED
// StandardMaterial's fragment stage (render-pipeline declaration 19.3 point 4; the C++ side is
// include/engine/render/StandardMaterial.hpp and ShaderAbi.hpp's kStandard* and StandardMaterialParameters, Design
// Invariant RD-4): its textures base (Mesh3D.hlsli's meshTexture, t0), emissive, ORM, normal map at t0 to t3, its
// parameters at b0, the view's lights after them (t4, t5). Bevy's pbr_fragment.wesl and pbr_functions.wesl's
// apply_pbr_lighting with StandardMaterial's parts.
#define GYO_LIGHTING_VIEW_REGISTER t4
#define GYO_LIGHTING_POINTS_REGISTER t5
#include "Mesh3D.hlsli"
#include "Color.hlsli"
#include "Lighting.hlsli"
#include "Pbr.hlsli"

Texture2D<float4> emissiveTexture : register(t1, space2);
SamplerState emissiveSampler : register(s1, space2);
Texture2D<float4> ormTexture : register(t2, space2);
SamplerState ormSampler : register(s2, space2);
Texture2D<float4> normalMapTexture : register(t3, space2);
SamplerState normalMapSampler : register(s3, space2);

cbuffer StandardMaterialParameters : register(b0, space3)
{
    float4 baseColor;
    // x, y, z the emissive light; w the exposure's weight on it.
    float4 emissive;
    // x the perceptual roughness, y the metallic, z the reflectance.
    float4 surface;
    // x a normal map, y its green flipped, z both faces lit as the front.
    float4 flags;
};

// The surface's light at this pixel, the camera's exposure applied (rgb), and its alpha.
float4 StandardMaterialLight(Mesh3DVarying input, bool isFront)
{
    // The base colour picture is sampled decoded (Rgba8UnormSrgb); the instance's colour is bytes.
    const float4 base = meshTexture.Sample(meshSampler, input.uv) * baseColor * float4(SrgbToLinear(input.color.rgb), input.color.a);
    const float3 orm = ormTexture.Sample(ormSampler, input.uv).rgb;
    const float perceptualRoughness = surface.x * orm.g;
    const float metallic = surface.y * orm.b;
    const float occlusion = orm.r;
    float3 N = normalize(input.worldNormal);
    // A normal map, when the material has one and the mesh its tangents (pbr_functions.wesl:148-172, 175-213): the TBN
    // neither normalized nor made orthogonal again, the result normalized.
    if (flags.x > 0.5f && dot(input.worldTangent.xyz, input.worldTangent.xyz) > 0.0f)
    {
        float3 Nt = normalMapTexture.Sample(normalMapSampler, input.uv).rgb * 2.0f - 1.0f;
        if (flags.y > 0.5f)
        {
            Nt.y = -Nt.y;
        }
        const float3 T = input.worldTangent.xyz;
        const float3 B = input.worldTangent.w * cross(input.worldNormal, T);
        N = normalize(Nt.x * T + Nt.y * B + Nt.z * input.worldNormal);
    }
    // Both faces lit as the front: the back face's normal turned round (Bevy's double_sided).
    if (flags.z > 0.5f && !isFront)
    {
        N = -N;
    }
    const GpuViewLighting view = viewLighting[0];
    const float exposure = view.cameraPositionExposure.w;
    const float3 V = normalize(view.cameraPositionExposure.xyz - input.worldPosition);
    const PbrSurface s = PbrSurfaceOf(input.worldPosition, N, V, base.rgb, perceptualRoughness, metallic, surface.z);
    // pbr_functions.wesl:822,832,850: the emissive light by the alpha, the exposure on it by its weight.
    const float3 emitted = emissive.rgb * emissiveTexture.Sample(emissiveSampler, input.uv).rgb * base.a * lerp(1.0f, exposure, emissive.w);
    return float4(PbrLight(s, occlusion) * exposure + emitted, base.a);
}

#endif
