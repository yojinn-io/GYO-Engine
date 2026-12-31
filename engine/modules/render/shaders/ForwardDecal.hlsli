// Ported from Bevy (bevy_pbr/src/decal/forward.wesl; 6a911653f), modified. MIT License: licenses/Bevy-LICENSE-MIT.txt.
#ifndef GYO_RENDER_FORWARD_DECAL_INCLUDED
#define GYO_RENDER_FORWARD_DECAL_INCLUDED
// A forward decal's fragment (E declaration E.6.2 point 2; Bevy's get_forward_decal_info,
// bevy_pbr/src/decal/forward.wesl:23-52): a quad drawn without the depth test over the surface the camera's depth
// prepass saw at this pixel, taking the point of that surface along the view ray, the quad's uv moved to it (parallax)
// and an alpha fading with the surface's distance from the quad along its normal. The quad is ForwardDecalModel's (or
// one laid out as it: uv along its local x and z, its tangent along local x, its normal along local y), its size its
// instance's scale (Mesh3DVarying::instanceScale). It reads the view's prepass depth (view texture slot 5, which a pass
// without one does not draw a shader reading) and the view's buffer (Lighting.hlsli): a shader includes Lighting.hlsli
// (or Fog.hlsli) first. The built-in decal shaders and a game's own include this file.
#include "Mesh3D.hlsli"
#include "ViewTextures.hlsli"

struct ForwardDecalInfo
{
    // The surface's point along the view ray, its uv on the quad, and the decal's alpha there (0 to 1).
    float3 worldPosition;
    float2 uv;
    float alpha;
};

// The decal's information at this fragment; inverseDepthFade 1 / the distance along the quad's normal at which it has
// faded out (ForwardDecalParameters).
ForwardDecalInfo GetForwardDecalInfo(Mesh3DVarying input, float inverseDepthFade)
{
    const GpuView view = viewBuffer[0];
    // Toward the camera along this pixel's view ray: a perspective camera's, the line to its position; an orthographic
    // camera's, against its forward axis, where the view depth grows (Bevy takes the line to the position for both,
    // forward.wesl:27). Orthographic: its projection's inverse leaves w alone, viewFromClip's w column's first three
    // lanes exactly zero (as CameraFacing.hlsli's CameraIsOrthographic of the projection itself).
    const bool orthographic = all(float3(view.viewFromClip[0].w, view.viewFromClip[1].w, view.viewFromClip[2].w) == 0.0f);
    const float3 V = orthographic ? -normalize(view.viewDepth.xyz) : normalize(view.cameraPositionExposure.xyz - input.worldPosition);
    // The quad's tangent frame, each of its axes over the quad's size along it: the change of uv per world distance.
    const float3 N = normalize(input.worldNormal);
    const float3 T = input.worldTangent.xyz;
    const float3 B = input.worldTangent.w * cross(N, T);
    const float3 Vt = float3(dot(V, T), dot(V, B), dot(V, N));
    // The fragment's view depth and the surface's (the prepass depth back in view space by the projection's inverse).
    uint width;
    uint height;
    viewPrepassDepth.GetDimensions(width, height);
    const float depth = viewPrepassDepth.SampleLevel(viewPrepassDepthSampler, input.position.xy / float2(width, height), 0.0f);
    ForwardDecalInfo info;
    // The clear's 1: no surface here to lie on. A slanted near plane tilts the far plane with it, so that 1 is no longer a
    // far point: it may be one behind the eye, or no point at all.
    if (depth >= 1.0f)
    {
        info.worldPosition = input.worldPosition;
        info.uv = input.uv;
        info.alpha = 0.0f;
        return info;
    }
    const float fragmentDepth = dot(view.viewDepth, float4(input.worldPosition, 1.0f));
    // From the fragment's own point of this pixel's line, as far as the two depths differ: with a slanted near plane
    // (PerspectiveProjection::nearClipPlane) a depth alone tells no distance. The point's z and w before the division by
    // w: a perspective camera's w is 1 / its view depth.
    const float fragmentW = orthographic ? 1.0f : 1.0f / fragmentDepth;
    const float2 surfaceView = float2(fragmentDepth * fragmentW, fragmentW) + (depth - input.position.z) * view.viewFromClip[2].zw;
    const float surfaceDepth = surfaceView.x / surfaceView.y;
    // The distance along V from the fragment to the surface, signed (toward the camera positive): the view depth
    // changes by dot(viewDepth.xyz, V) per unit along V. Bevy takes the depths' difference as that distance, always
    // toward the camera (forward.wesl:39-50); taken exactly, a surface behind the quad moves the other way.
    const float along = (surfaceDepth - fragmentDepth) / dot(view.viewDepth.xyz, V);
    info.worldPosition = input.worldPosition + V * along;
    // uv runs along the tangent (u) and against the bitangent (v falls along it, Tangents.hpp), one per local unit.
    info.uv = input.uv + along * float2(Vt.x / input.instanceScale.x, -Vt.y / input.instanceScale.z);
    info.alpha = saturate(1.0f - abs(along * Vt.z) * inverseDepthFade);
    return info;
}
#endif
