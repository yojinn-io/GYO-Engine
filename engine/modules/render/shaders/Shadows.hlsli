// Ported from Bevy (bevy_pbr/src/render/shadows.wesl, shadow_sampling.wesl; bevy_render/src/maths.wesl; 6a911653f),
// modified. MIT License: licenses/Bevy-LICENSE-MIT.txt.
// ShadowGaussian is, through Bevy, Ignacio Castano's (the-witness.net/news/2013/09/shadow-mapping-summary-part-1), whose
// page states no licence: not confirmed; it is to be replaced by our own. PointShadowBasis is Duff et al. 2017 (JCGT):
// its licence is not confirmed.
#ifndef GYO_RENDER_SHADOWS_INCLUDED
#define GYO_RENDER_SHADOWS_INCLUDED
// What the view's textures give a lit surface (C declaration 2.3 point 7, 3.3 point 7; Design Invariant RD-21;
// ViewTextures.hlsli): the directional lights' shadows as Bevy's (bevy_pbr/src/render/shadows.wesl:134-262: the
// cascade by view depth, the biases, no shadow outside the cascade's box, the overlap blended with the next cascade;
// shadow_sampling.wesl:9-25, 101-143: one comparison sample or Castano's nine), the spot lights' on the same array
// (fetch_spot_shadow, shadows.wesl:69-132, through the light's own clip from world), the point lights' cubes
// (fetch_point_shadow, :17-67, and sample_shadow_cubemap's 2x2 or eight Gaussian samples, shadow_sampling.wesl:318-
// 529), the ambient occlusion and the environment's light; where a view has none of a texture its fallback gives
// none (lit, not occluded, black). A shader includes ViewTextures.hlsli and Lighting.hlsli first; Pbr.hlsli's PbrLight
// reads what its flags say.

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

// The shadow array's layer at a position already in a view's clip space (a cascade's, a spot light's), filtered as
// the view says; outside the view's box, lit.
float ArrayShadow(GpuView view, float4 clip, float layer)
{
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
    if (view.counts.w == GYO_SHADOW_FILTER_HARDWARE_2X2)
    {
        return ShadowSample(uv, ndc.z, layer);
    }
    return ShadowGaussian(uv, ndc.z, layer);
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
    return ArrayShadow(view, clip, (float)(view.directional[i].shadow.x + (int)c));
}

// A spot light's shadow at a world position (fetch_spot_shadow): the position moved towards the light by the depth bias
// and along the normal by the normal bias times its distance along the light's axis, then into its view's clip space;
// outside its view, lit.
float SpotShadow(GpuView view, GpuPointLight light, float3 position, float3 normal)
{
    const float3 surfaceToLight = light.positionInverseSquareRange.xyz - position;
    const float distanceToLight = dot(light.spotDirectionScale.xyz, -surfaceToLight);
    const float3 p = position + light.shadowBiases.x * normalize(surfaceToLight) + light.shadowBiases.y * distanceToLight * normal;
    const float4 clip = light.clipFromWorld[0] * p.x + light.clipFromWorld[1] * p.y + light.clipFromWorld[2] * p.z + light.clipFromWorld[3];
    return ArrayShadow(view, clip, (float)light.shadow.x);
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

// Whether the reference depth is no farther than the point shadows' cube at a direction from the light (a cube's space
// is the world's: both left-handed, no z flipped, C declaration 3.3 point 3).
float PointShadowSample(float3 direction, float depth, float cube)
{
    return viewPointShadows.SampleCmpLevelZero(viewPointShadowsSampler, float4(direction, cube), depth);
}

// The radius of a point light's Gaussian samples per unit of distance to it (Bevy's POINT_SHADOW_SCALE,
// shadow_sampling.wesl:68).
static const float kPointShadowScale = 0.003f;

// Two unit axes across a unit direction (Bevy's orthonormalize, bevy_render/src/maths.wesl:84-91; Duff et al. 2017).
void PointShadowBasis(float3 z, out float3 x, out float3 y)
{
    const float sign = z.z >= 0.0f ? 1.0f : -1.0f;
    const float a = -1.0f / (sign + z.z);
    const float b = z.x * z.y * a;
    x = float3(1.0f + sign * z.x * z.x * a, sign * b, -sign * z.x);
    y = float3(b, sign + z.y * z.y * a, -z.y);
}

// A point light's shadow at a world position (fetch_point_shadow): the distance to the light along its greatest axis
// (the face's: the faces are at 45 degrees), the position moved along the normal by the normal bias times it and
// towards the light by the depth bias, its depth on the face from the moved position's greatest axis; one comparison
// sample, or Bevy's Gaussian: eight samples on D3D's 8x MSAA pattern across the direction, 0.003 times the distance
// apart (sample_shadow_cubemap_gaussian, shadow_sampling.wesl:66-99, 415-453).
float PointShadow(GpuView view, GpuPointLight light, float3 position, float3 normal)
{
    const float3 surfaceToLight = light.positionInverseSquareRange.xyz - position;
    const float3 a = abs(surfaceToLight);
    const float distanceToLight = max(a.x, max(a.y, a.z));
    const float3 p = position + light.shadowBiases.y * distanceToLight * normal + light.shadowBiases.x * normalize(surfaceToLight);
    const float3 fromLight = p - light.positionInverseSquareRange.xyz;
    const float3 b = abs(fromLight);
    const float major = max(b.x, max(b.y, b.z));
    const float depth = light.shadowBiases.z + light.shadowBiases.w / major;
    const float cube = (float)light.shadow.x;
    if (view.counts.w == GYO_SHADOW_FILTER_HARDWARE_2X2)
    {
        return PointShadowSample(fromLight, depth, cube);
    }
    static const float2 kPositions[8] = {float2(0.125f, -0.375f), float2(-0.125f, 0.375f), float2(0.625f, 0.125f), float2(-0.375f, -0.625f),
                                         float2(-0.625f, 0.625f), float2(-0.875f, -0.125f), float2(0.375f, 0.875f), float2(0.875f, -0.875f)};
    static const float kWeights[8] = {0.157112f, 0.157112f, 0.138651f, 0.130251f, 0.114946f, 0.114946f, 0.107982f, 0.079001f};
    float3 x;
    float3 y;
    PointShadowBasis(normalize(fromLight), x, y);
    const float scale = kPointShadowScale * distanceToLight;
    float sum = 0.0f;
    for (uint k = 0; k < 8; ++k)
    {
        sum += kWeights[k] * PointShadowSample(fromLight + (kPositions[k].x * x + kPositions[k].y * y) * scale, depth, cube);
    }
    return sum;
}

// The ambient occlusion at a pixel of the view's target (C4; the fallback, one white texel, occludes nothing).
float ViewAmbientOcclusion(float2 pixel)
{
    uint width;
    uint height;
    viewAmbientOcclusion.GetDimensions(width, height);
    return viewAmbientOcclusion.SampleLevel(viewAmbientOcclusionSampler, pixel / float2(width, height), 0.0f);
}

// The environment's cubes along a direction of the cubes' space (C3; Pbr.hlsli turns a world direction into it and
// weighs them as Bevy's environment_map_light; the fallback cubes are black): the diffuse cube's level 0, the specular
// cube's level `level` (between its two nearest levels).
float3 ViewEnvironmentDiffuse(float3 direction)
{
    return viewEnvironmentDiffuse.SampleLevel(viewEnvironmentDiffuseSampler, direction, 0.0f).rgb;
}
float3 ViewEnvironmentSpecular(float3 direction, float level)
{
    return viewEnvironmentSpecular.SampleLevel(viewEnvironmentSpecularSampler, direction, level).rgb;
}
#endif
