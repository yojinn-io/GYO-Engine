// A sky with a black hole in it (v8-product-pvp-black-hole-sky). Drawn on a cube round the camera, behind everything:
// its vertex stage keeps the cube at the camera and puts it at the far plane, so the depth test leaves only the pixels
// nothing else covers. The mesh's own place does not matter.
//
// The picture (texture 0) is a panorama, u = 0.5 + atan2(-z, x) / 2pi, v = acos(y) / pi (render's IblBake.hpp), with
// one column more on each side, a copy of the other side's: the sampler does not wrap. Its colour is 1 - e^-light, so
// eight bits hold the whole range about as evenly as the screen shows it; its alpha the clouds' shape (0 none, 1 whole).
//
// skies-src/black_hole_sky.py makes the picture, and computes the same sky for the light: a formula changed here is
// changed there. Angles are degrees. Every parameter may be mixed with another look's.
#include "Mesh3D.hlsli"

cbuffer Sky : GYO_MATERIAL_PARAMETERS_REGISTER
{
    float brightness;      // of light 1 in the picture (cd/m^2), as a Skybox's
    float yaw;             // where the hole is: from +Z towards +X, and up from the horizon
    float elevation;
    float radius;          // of the black disc (0: none), and the softness of its edge
    float edge;
    float lens;            // the Einstein radius: how far the sky round the hole is bent
    float lens_soft;       // 1: the sky is only squeezed, 0: as a point bends it
    float lens_far;        // no bending beyond about this
    float swirl;           // the turn of the sky at the middle, and how far it reaches
    float swirl_width;
    float near_gain;       // the sky's light next to the hole, back to 1 at near_far radii
    float near_far;
    float cloud;           // how dark the thin clouds are
    float arcs;            // dark bands wound round the hole, and how far they reach (radii)
    float arcs_far;
    float light_cap;       // no light above this (the sun goes out)
    float ring;            // the thin ring's light, its place (radii) and width
    float ring_at;
    float ring_width;
    float halo;            // the glow outside the ring, and how fast it falls off
    float3 ring_color;
    float halo_width;
    float3 halo_color;
    float rays;            // beams out from the ring, of the halo's colour, and how far
    float3 ramp_dark;      // the sky's own colours replaced by these three, by how light it is there
    float ramp;            // ... the share replaced
    float3 ramp_mid;
    float ramp_scale;
    float3 ramp_hot;
    float rays_length;
    float3 haze_color;     // linear light of the haze at the horizon (the fog's colour), its strength and height
    float haze;
    float haze_height;
};

#ifdef GYO_STAGE_VERTEX

Mesh3DVarying VertexMain(Mesh3DVertex input)
{
    Mesh3DVarying output = Mesh3DVaryingOf(input);
    output.worldPosition = worldFromView[3].xyz + input.position;
    output.position = mul(float4(output.worldPosition, 1.0f), clipFromWorld);
    output.position.z = output.position.w;
    return output;
}

#else

#include "Color.hlsli"
#include "Lighting.hlsli"
#include "Tonemapping.hlsli"

static const float kPi = 3.14159265358979f;
static const float kDegree = kPi / 180.0f;
// One side of the ring brighter than the other, and which (from up, to the right); how tightly the bands wind.
static const float kRingSide = 0.55f;
static const float kRingSideAt = 250.0f * kDegree;
static const float kArcsWind = 1.6f;

float HashAt(int3 at)
{
    uint h = asuint(at.x) * 374761393u + asuint(at.y) * 668265263u + asuint(at.z) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return float(h) / 4294967295.0f;
}

// Value noise, 0 to 1.
float NoiseAt(float3 p)
{
    const float3 cell = floor(p);
    const int3 i = int3(cell);
    const float3 f = p - cell;
    const float3 t = f * f * f * (f * (f * 6.0f - 15.0f) + 10.0f);
    const float4 low = float4(HashAt(i), HashAt(i + int3(1, 0, 0)), HashAt(i + int3(0, 1, 0)), HashAt(i + int3(1, 1, 0)));
    const float4 high = float4(HashAt(i + int3(0, 0, 1)), HashAt(i + int3(1, 0, 1)), HashAt(i + int3(0, 1, 1)), HashAt(i + int3(1, 1, 1)));
    const float4 plane = lerp(low, high, t.z);
    const float2 row = lerp(plane.xy, plane.zw, t.y);
    return lerp(row.x, row.y, t.x);
}

float Fbm4(float3 p)
{
    float sum = 0.0f;
    float weight = 0.5f;
    for (int octave = 0; octave < 4; ++octave)
    {
        sum += weight * NoiseAt(p);
        weight *= 0.5f;
        p = float3((p.x * 0.8f - p.y * 0.6f) * 2.03f + 5.1f, (p.x * 0.6f + p.y * 0.8f) * 2.03f + 11.3f, p.z * 2.03f + 3.7f);
    }
    return sum / 0.9375f;
}

// The picture along a direction: its light and the clouds' shape.
float4 PictureAt(float3 direction)
{
    float2 size;
    meshTexture.GetDimensions(size.x, size.y);
    const float u = 0.5f + atan2(-direction.z, direction.x) / (2.0f * kPi);
    const float v = acos(clamp(direction.y, -1.0f, 1.0f)) / kPi;
    const float4 texel = meshTexture.SampleLevel(meshSampler, float2((u * (size.x - 2.0f) + 1.0f) / size.x, v), 0.0f);
    // The brightest byte stands for all the light above it.
    return float4(-log(1.0f - min(texel.rgb, 254.5f / 255.0f)), texel.a);
}

// The sky's light (linear, of the picture's scale) along a world direction.
float3 SkyLight(float3 direction)
{
    const float2 at = float2(yaw, elevation) * kDegree;
    const float3 hole = float3(cos(at.y) * sin(at.x), sin(at.y), cos(at.y) * cos(at.x));
    const float3 up = normalize(float3(0.0f, 1.0f, 0.0f) - hole * hole.y);
    const float3 right = cross(up, hole);
    const float theta = acos(clamp(dot(direction, hole), -1.0f, 1.0f)) / kDegree;
    const float phi = atan2(dot(direction, right), dot(direction, up));

    // Where the light seen here comes from: bent towards the hole, and turned round it.
    const float bend = lerp(lens * lens / max(theta, 0.05f), 0.92f * lens * lens * theta / max(theta * theta + lens * lens, 0.0001f), lens_soft);
    const float source = clamp(theta - bend * exp(-(theta / lens_far) * (theta / lens_far)), -170.0f, 170.0f) * kDegree;
    const float turned = phi + swirl * kDegree * exp(-(theta / swirl_width) * (theta / swirl_width));
    const float3 from = hole * cos(source) + (up * cos(turned) + right * sin(turned)) * sin(source);
    const float4 picture = PictureAt(from);
    float3 light = picture.rgb;
    light *= min(1.0f, light_cap / max(TonemappingLuminance(light), 0.0001f));
    light *= 1.0f - cloud * picture.a;

    const float disc = max(radius, 0.0001f);
    const float inRadii = theta / disc;
    if (arcs > 0.0f && inRadii > 1.0f && inRadii < arcs_far)
    {
        const float r = log(inRadii);
        const float wound = phi + kArcsWind * r;
        const float reach = smoothstep(1.0f, 1.15f, inRadii) * (1.0f - smoothstep(1.6f, arcs_far, inRadii));
        light *= 1.0f - arcs * reach * smoothstep(0.40f, 0.62f, Fbm4(float3(cos(wound) * 1.6f, sin(wound) * 1.6f, r * 7.0f)));
    }
    light *= lerp(near_gain, 1.0f, smoothstep(disc, disc * near_far, theta));

    const float level = 1.0f - exp(-TonemappingLuminance(light) * ramp_scale);
    const float3 ramped = ramp_dark + (ramp_mid - ramp_dark) * smoothstep(0.0f, 0.55f, level) + (ramp_hot - ramp_mid) * smoothstep(0.45f, 1.0f, level);
    light = lerp(light, ramped, ramp);

    if (radius > 0.0f)
    {
        const float ringAngle = ring_at * radius;
        const float across = (theta - ringAngle) / ring_width;
        light += ring_color * (ring * exp(-across * across) * (1.0f + kRingSide * cos(phi - kRingSideAt)) / (1.0f + kRingSide));
        float glow = theta > ringAngle ? halo * exp(-(theta - ringAngle) / halo_width) : 0.0f;
        // Beyond six lengths nothing is left of the longest beam to see.
        if (rays > 0.0f && theta > radius && theta < radius + 9.6f * rays_length)
        {
            const float2 round = float2(cos(phi), sin(phi));
            const float beam = 0.6f * NoiseAt(float3(round * 5.0f, 1.7f)) + 0.4f * NoiseAt(float3(round * 15.0f, 8.3f));
            const float reach = rays_length * (0.4f + 1.2f * NoiseAt(float3(round * 3.0f, 5.1f)));
            glow += rays * smoothstep(0.48f, 0.80f, beam) * exp(-(theta - radius) / reach);
        }
        light += halo_color * glow;
        light *= smoothstep(radius - edge, radius + edge, theta);
    }
    const float height = asin(clamp(direction.y, -1.0f, 1.0f)) / kDegree;
    light = lerp(light, haze_color, haze * exp(-max(height, 0.0f) / haze_height));
    return max(light, 0.0f);
}

float4 main(Mesh3DVarying input) : SV_Target0
{
    const GpuView view = viewBuffer[0];
    const float3 light = SkyLight(normalize(input.worldPosition - view.cameraPositionExposure.xyz)) * brightness * view.cameraPositionExposure.w;
#if GYO_TARGET_LINEAR
    return float4(light, 1.0f);
#else
    // As the Engine's sky: graded, tonemapped and encoded here (render's skybox.frag.hlsl).
    return float4(LinearToSrgb(ToneMapping(view.counts.z, light, view.grading)), 1.0f);
#endif
}

#endif
