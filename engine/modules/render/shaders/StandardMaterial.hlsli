// Ported from Bevy (bevy_pbr/src/render/pbr_fragment.wesl, pbr_functions.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
#ifndef GYO_RENDER_STANDARD_MATERIAL_INCLUDED
#define GYO_RENDER_STANDARD_MATERIAL_INCLUDED
// StandardMaterial's fragment stage (render-pipeline declaration 19.3 point 4; the C++ side is
// include/engine/render/StandardMaterial.hpp and ShaderAbi.hpp's kStandard* and StandardMaterialParameters, Design
// Invariant RD-4): its textures base (Mesh3D.hlsli's meshTexture, t0), emissive, ORM, normal map at t0 to t3, its
// parameters at b0, the view's shadows, point shadows, environment cubes and ambient occlusion after them (t4 to t8:
// of the view's textures, GYO_VIEW_SHADOWS reads the shadow array, GYO_VIEW_POINT_SHADOWS the point lights' cubes,
// GYO_VIEW_ENVIRONMENT the environment's diffuse and specular cubes, GYO_VIEW_AMBIENT_OCCLUSION the occlusion;
// ViewTextures.hlsli), then the view's lights (t9, t10). Bevy's pbr_fragment.wesl and pbr_functions.wesl's
// apply_pbr_lighting with StandardMaterial's parts.
#define GYO_VIEW_SHADOWS 1
#define GYO_VIEW_POINT_SHADOWS 1
#define GYO_VIEW_ENVIRONMENT 1
#define GYO_VIEW_AMBIENT_OCCLUSION 1
#include "Mesh3D.hlsli"
#include "Color.hlsli"
#include "Lighting.hlsli"
#include "Pbr.hlsli"
#include "StandardMaterialParameters.hlsli"

Texture2D<float4> emissiveTexture : register(t1, space2);
SamplerState emissiveSampler : register(s1, space2);
Texture2D<float4> ormTexture : register(t2, space2);
SamplerState ormSampler : register(s2, space2);
Texture2D<float4> normalMapTexture : register(t3, space2);
SamplerState normalMapSampler : register(s3, space2);


// The surface's light at this pixel, the camera's exposure applied (rgb), and its alpha.
float4 StandardMaterialLight(Mesh3DVarying input, bool isFront)
{
    // The base colour picture is sampled decoded (Rgba8UnormSrgb); the instance's colour is bytes.
    const float4 base = meshTexture.Sample(meshSampler, input.uv) * baseColor * float4(SrgbToLinear(input.color.rgb), input.color.a);
    const float3 orm = ormTexture.Sample(ormSampler, input.uv).rgb;
    const float perceptualRoughness = surface.x * orm.g;
    const float metallic = surface.y * orm.b;
    const float occlusion = orm.r;
    // A mesh without normals (zero ones): the triangle's own, turned to face the camera below (worked out for every
    // pixel: derivatives in uniform control flow).
    const float3 faceNormal = normalize(cross(ddx(input.worldPosition), ddy(input.worldPosition)));
    const bool hasNormal = dot(input.worldNormal, input.worldNormal) > 0.0f;
    float3 N = hasNormal ? normalize(input.worldNormal) : faceNormal;
    // A normal map, when the material has one and the mesh its tangents (pbr_functions.wesl:148-172, 175-213): the TBN
    // neither normalized nor made orthogonal again, the result normalized. Its z is always made again from x and y
    // (Godot's scene_forward_clustered.glsl:1442, "always ignore Z, as it can be RG packed"): a BC5 normal map holds
    // two channels, and the material is made before its picture is loaded, so it cannot know which kind it gets.
    // Sampled for every pixel (a material without one has its white texture bound): its level is chosen by derivatives,
    // which need uniform control flow, and the tangents below may differ between pixels.
    const float4 normalTexel = normalMapTexture.Sample(normalMapSampler, input.uv);
    if (flags.x > 0.5f && dot(input.worldTangent.xyz, input.worldTangent.xyz) > 0.0f)
    {
        float3 Nt;
        Nt.xy = normalTexel.rg * 2.0f - 1.0f;
        Nt.z = sqrt(saturate(1.0f - dot(Nt.xy, Nt.xy)));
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
    const GpuView view = viewBuffer[0];
    const float exposure = view.cameraPositionExposure.w;
    const float3 V = normalize(view.cameraPositionExposure.xyz - input.worldPosition);
    if (!hasNormal && dot(N, V) < 0.0f)
    {
        N = -N;
    }
    PbrSurface s = PbrSurfaceOf(input.worldPosition, N, V, base.rgb, perceptualRoughness, metallic, surface.z);
    // The shadows' offset goes along the mesh's normal (Bevy's world_normal), or the face's for a mesh without one.
    s.shadowNormal = hasNormal ? normalize(input.worldNormal) : faceNormal;
    s.receivesShadows = (input.instanceFlags & GYO_INSTANCE_NOT_SHADOW_RECEIVER) == 0u;
    s.pixel = input.position.xy;
    // pbr_functions.wesl:822,832,850: the emissive light by the alpha, the exposure on it by its weight.
    const float3 emitted = emissive.rgb * emissiveTexture.Sample(emissiveSampler, input.uv).rgb * base.a * lerp(1.0f, exposure, emissive.w);
    // pbr_fragment.wesl:519-551: the ORM texture's occlusion, then the view's (a draw that writes no depth reads the
    // white fallback: it is not in the prepass the occlusion is worked out from, mesh.rs:3591-3594).
    float3 diffuseOcclusion = float3(occlusion, occlusion, occlusion);
    float specularOcclusion = 1.0f;
    PbrViewAmbientOcclusion(s, base.rgb, diffuseOcclusion, specularOcclusion);
    return float4(PbrLight(s, diffuseOcclusion, specularOcclusion) * exposure + emitted, base.a);
}

#endif
