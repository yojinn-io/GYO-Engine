#ifndef GYO_RENDER_SHADOWS_INCLUDED
#define GYO_RENDER_SHADOWS_INCLUDED
// What the view's textures a shader reads give a lit surface (C declaration 2.3 point 7; Design Invariant RD-21), each
// under its flag (ViewTextures.hlsli): the directional lights' shadows as Bevy's (bevy_pbr/src/render/shadows.wesl:134-262: the cascade by view depth, the biases, no shadow
// outside the cascade's box, the overlap blended with the next cascade; shadow_sampling.wesl:9-25, 101-143: one
// comparison sample or Castano's nine), and the point lights' shadows, the ambient occlusion and the environment's
// light, which C2 to C4 fill: until a view has them its fallbacks give none (lit, not occluded, black). A shader
// includes ViewTextures.hlsli and Lighting.hlsli first; Pbr.hlsli's PbrLight then uses these.

#ifdef GYO_VIEW_SHADOWS
// Whether the reference depth is no farther than the shadow array's layer at uv: 1 lit, 0 in shadow, between them at
// a shadow's edge (GYO's depth is 0 near, 1 far: LESS_OR_EQUAL, where Bevy's reverse-Z compares GreaterEqual).
float ShadowSample(float2 uv, float depth, float layer)
{
    return viewShadows.SampleCmpLevelZero(viewShadowsSampler, float3(uv, layer), depth);
}

// Castano's 5x5 Gaussian as nine bilinear comparison samples (sample_shadow_map_castano_thirteen).
float ShadowGaussian(float2 uv, float depth, float layer)
{
    uint width;
    uint height;
    uint layers;
    viewShadows.GetDimensions(width, height, layers);
    const float2 size = float2(width, height);
    const float2 inverseSize = 1.0f / size;
    const float2 texel = uv * size;
    float2 base = floor(texel + 0.5f);
    const float s = texel.x + 0.5f - base.x;
    const float t = texel.y + 0.5f - base.y;
    base = (base - 0.5f) * inverseSize;

    const float uw0 = 4.0f - 3.0f * s;
    const float uw1 = 7.0f;
    const float uw2 = 1.0f + 3.0f * s;
    const float u0 = (3.0f - 2.0f * s) / uw0 - 2.0f;
    const float u1 = (3.0f + s) / uw1;
    const float u2 = s / uw2 + 2.0f;
    const float vw0 = 4.0f - 3.0f * t;
    const float vw1 = 7.0f;
    const float vw2 = 1.0f + 3.0f * t;
    const float v0 = (3.0f - 2.0f * t) / vw0 - 2.0f;
    const float v1 = (3.0f + t) / vw1;
    const float v2 = t / vw2 + 2.0f;

    float sum = 0.0f;
    sum += uw0 * vw0 * ShadowSample(base + float2(u0, v0) * inverseSize, depth, layer);
    sum += uw1 * vw0 * ShadowSample(base + float2(u1, v0) * inverseSize, depth, layer);
    sum += uw2 * vw0 * ShadowSample(base + float2(u2, v0) * inverseSize, depth, layer);
    sum += uw0 * vw1 * ShadowSample(base + float2(u0, v1) * inverseSize, depth, layer);
    sum += uw1 * vw1 * ShadowSample(base + float2(u1, v1) * inverseSize, depth, layer);
    sum += uw2 * vw1 * ShadowSample(base + float2(u2, v1) * inverseSize, depth, layer);
    sum += uw0 * vw2 * ShadowSample(base + float2(u0, v2) * inverseSize, depth, layer);
    sum += uw1 * vw2 * ShadowSample(base + float2(u1, v2) * inverseSize, depth, layer);
    sum += uw2 * vw2 * ShadowSample(base + float2(u2, v2) * inverseSize, depth, layer);
    return sum * (1.0f / 144.0f);
}

// The shadow of directional light i's cascade c at a world position (sample_directional_cascade): the position moved
// along the normal by the normal bias in texels of the cascade and towards the light by the depth bias; outside the
// cascade's box, lit.
float DirectionalCascadeShadow(GpuView view, uint i, uint c, float3 position, float3 normal)
{
    const GpuCascade cascade = view.directional[i].cascades[c];
    const float4 biases = view.directional[i].shadowBiases;
    const float3 p = position + biases.y * cascade.texelSizeFarBound.x * normal + biases.x * view.directional[i].towardLight.xyz;
    const float4 clip = cascade.clipFromWorld[0] * p.x + cascade.clipFromWorld[1] * p.y + cascade.clipFromWorld[2] * p.z + cascade.clipFromWorld[3];
    if (clip.w <= 0.0f)
    {
        return 1.0f;
    }
    const float3 ndc = clip.xyz / clip.w;
    if (any(ndc.xy < float2(-1.0f, -1.0f)) || ndc.z < 0.0f || any(ndc > float3(1.0f, 1.0f, 1.0f)))
    {
        return 1.0f;
    }
    // Clip y is up, a texture's v down.
    const float2 uv = ndc.xy * float2(0.5f, -0.5f) + float2(0.5f, 0.5f);
    const float layer = (float)(view.directional[i].shadow.x + (int)c);
    if (view.counts.w == GYO_SHADOW_FILTER_HARDWARE_2X2)
    {
        return ShadowSample(uv, ndc.z, layer);
    }
    return ShadowGaussian(uv, ndc.z, layer);
}

// Directional light i's shadow at a world position (fetch_directional_shadow): the first cascade whose far bound the
// view depth is short of, blended in the overlap with the next; past the last cascade, or no shadow, lit.
float DirectionalShadow(GpuView view, uint i, float3 position, float3 normal)
{
    const uint cascades = (uint)view.directional[i].shadow.y;
    const float viewZ = dot(view.viewDepth, float4(position, 1.0f));
    uint c = 0;
    while (c < cascades && viewZ >= view.directional[i].cascades[c].texelSizeFarBound.y)
    {
        ++c;
    }
    if (c >= cascades)
    {
        return 1.0f;
    }
    float shadow = DirectionalCascadeShadow(view, i, c, position, normal);
    if (c + 1 < cascades)
    {
        const float farBound = view.directional[i].cascades[c].texelSizeFarBound.y;
        const float nextNear = (1.0f - view.directional[i].shadowBiases.z) * farBound;
        if (viewZ >= nextNear)
        {
            const float next = DirectionalCascadeShadow(view, i, c + 1, position, normal);
            shadow = lerp(shadow, next, (viewZ - nextNear) / (farBound - nextNear));
        }
    }
    return shadow;
}
#endif

#ifdef GYO_VIEW_POINT_SHADOWS
// The point lights' shadow while none is drawn (C2 replaces it with each light's own, from its layer and depth): the
// reference is the near plane, which no stored depth is nearer than, so it is lit.
static const float3 kNoPointShadowDirection = float3(0.0f, 0.0f, 1.0f);
static const float kNoPointShadowCube = 0.0f;
static const float kNearPlaneDepth = 0.0f;
float PointShadow()
{
    return viewPointShadows.SampleCmpLevelZero(viewPointShadowsSampler, float4(kNoPointShadowDirection, kNoPointShadowCube), kNearPlaneDepth);
}
#endif

#ifdef GYO_VIEW_AMBIENT_OCCLUSION
// The ambient occlusion at a pixel of the view's target (C4; the fallback, one white texel, occludes nothing).
float ViewAmbientOcclusion(float2 pixel)
{
    uint width;
    uint height;
    viewAmbientOcclusion.GetDimensions(width, height);
    return viewAmbientOcclusion.SampleLevel(viewAmbientOcclusionSampler, pixel / float2(width, height), 0.0f);
}
#endif

#ifdef GYO_VIEW_ENVIRONMENT
// The environment's light from the normal's and the reflection's directions (C3 fills the cubes and weighs them as
// Bevy's environment_map_light; the fallback cubes are black).
float3 ViewEnvironmentDiffuse(float3 N)
{
    return viewEnvironmentDiffuse.SampleLevel(viewEnvironmentDiffuseSampler, N, 0.0f).rgb;
}
float3 ViewEnvironmentSpecular(float3 R)
{
    return viewEnvironmentSpecular.SampleLevel(viewEnvironmentSpecularSampler, R, 0.0f).rgb;
}
#endif
#endif
