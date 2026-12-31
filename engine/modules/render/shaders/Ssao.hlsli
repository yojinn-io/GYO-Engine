// Ported from Bevy (bevy_pbr/src/ssao/preprocess_depth.wesl, ssao.wesl; bevy_render/src/maths.wesl; 6a911653f),
// modified. MIT License: licenses/Bevy-LICENSE-MIT.txt. Bevy's is after Intel's XeGTAO (MIT:
// licenses/XeGTAO-LICENSE.txt). SsaoFastAcos's coefficients are Eberly's, by way of Lagarde's article on inverse
// trigonometric functions for GPUs: its licence is not confirmed.
// What the three SSAO compute passes share (C declaration 5.3 point 4; render's ShaderAbi.hpp SsaoParameters, Prepass.hpp
// SsaoPasses): a port of Bevy's bevy_pbr/src/ssao (preprocess_depth.wesl, ssao.wesl, spatial_denoise.wesl, at
// 6a911653f), itself Visibility Bitmask AO on Intel's XeGTAO v1.30 (MIT). Each pass's registers follow
// SDL_GPU's compute layout: sampled textures t[n] and their samplers s[n] in space0, read-write storage textures u[n] in
// space1, the uniform b0 in space2.
//
// Where it differs from Bevy: GYO's depth runs 0 near to 1 far (not reverse-Z) and its view space looks down +z, so the
// depth chain holds the view-space depth (as XeGTAO's own, XeGTAO_PrefilterDepths16x16), not the depth target's value,
// which a 16-bit float cannot tell apart near 1; positions are rebuilt from it along each pixel's ray (any projection);
// the noise's Hilbert index is computed, not read from a texture; the depth differences are four bytes of an Rgba8Unorm
// target (Bevy packs them into an R32Uint, pack4x8unorm); taps that Bevy gathers are loaded (the same texels, clamped
// to the viewport).
#ifndef GYO_SSAO_HLSLI
#define GYO_SSAO_HLSLI

cbuffer SsaoParameters : register(b0, space2)
{
    // Clip to view space and world to view space (Matrix4's storage, mul(v, M)).
    row_major float4x4 viewFromClip;
    row_major float4x4 viewFromWorld;
    // x, y: the viewport's top-left pixel in the camera's target (its depth, its normals, its occlusion); z, w: its size.
    float4 viewport;
    // x, y: the viewport's size over the depth chain's (the chain is the viewport rounded up to 16 pixels); z, w: 0.
    float4 depthUvScale;
    // x: ScreenSpaceAmbientOcclusion::radius; y: its constantObjectThickness; z: the camera's clipFromView[0][0];
    // w: 0.
    float4 settings;
    // x: the slices; y: the samples per slice side; z, w: 0.
    uint4 counts;
};

static const float kSsaoPi = 3.1415926535897932384626433832795f;
static const float kSsaoHalfPi = 1.5707963267948966192313216916398f;
// The farthest view-space depth the chain holds (a 16-bit float's largest is 65504; an infinite far plane's depth 1).
static const float kSsaoFarthest = 65000.0f;

// The view-space position on the ray through uv (0, 0 the viewport's top left, 1, 1 its bottom right) at view-space
// depth viewZ: the points of its line at the depth target's values 0 and 0.5, taken back to view space, and the point
// of that line at that depth (a perspective's ray through the eye, an orthographic's parallel to z alike). With a slanted
// near plane (PerspectiveProjection::nearClipPlane) one of the two may lie at infinity (w 0): the line's direction is
// taken before the division by w, and its start is the one farther from that.
float3 SsaoViewPositionAt(float2 uv, float viewZ)
{
    const float2 ndc = float2(uv.x * 2.0f - 1.0f, 1.0f - 2.0f * uv.y);
    const float4 a = mul(float4(ndc, 0.0f, 1.0f), viewFromClip);
    const float4 b = mul(float4(ndc, 0.5f, 1.0f), viewFromClip);
    const float3 along = b.xyz * a.w - a.xyz * b.w;
    const float3 start = abs(a.w) >= abs(b.w) ? a.xyz / a.w : b.xyz / b.w;
    return start + along * ((viewZ - start.z) / along.z);
}

// The view-space depth of the depth target's value depth at uv. The clear's 1, nothing drawn there: the farthest, whatever
// the projection, as a slanted near plane tilts the far plane with it and would put that 1 elsewhere at each pixel.
float SsaoViewDepthOf(float2 uv, float depth)
{
    if (depth >= 1.0f) return kSsaoFarthest;
    const float2 ndc = float2(uv.x * 2.0f - 1.0f, 1.0f - 2.0f * uv.y);
    const float4 p = mul(float4(ndc, depth, 1.0f), viewFromClip);
    return p.w > 0.0f ? min(p.z / p.w, kSsaoFarthest) : kSsaoFarthest;
}

// Bevy's fast_acos (bevy_render/src/maths.wesl:154-159). An x a rounding past 1 (the dot product of two unit
// vectors along one line can be that) is taken as 1: the root of less than 0 is a NaN, which each GPU turns into a hidden
// or an open horizon as it likes (Bevy leaves it so).
float SsaoFastAcos(float x)
{
    const float ax = abs(x);
    float res = -0.156583f * ax + kSsaoHalfPi;
    res *= sqrt(max(1.0f - ax, 0.0f));
    return x >= 0.0f ? res : kSsaoPi - res;
}

#endif
