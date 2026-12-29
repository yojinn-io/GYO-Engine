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
//
// The eyes in the hole (v8-product-pvp-black-hole-eyes) are read from three more pictures, which skies-src/
// black_hole_eyes.py makes and describes: the drawn eyes, a table of where each is and when it opens, and which of them
// a direction may belong to.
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
    float eyes;            // the eyes' clock: 0 none, then doubling as the hole does: 1 as it has taken the sky, and on
    float eyes_stare;      // 0: they look about, never at the viewer; 1: all of them at the viewer
    float eyes_shut;       // 1: all shut
    float eyes_shake;      // 0: they are steady, in red; to 1: they shake, their red, green and blue ever further apart
    float eyes_still;      // 1: nothing of them moves, not even the unsteady hand
    float eyes_split;      // how far at eyes_shake 1, in half widths of an eye (0: never)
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

Texture2D<float4> eyesTexture : register(t1, space2);
SamplerState eyesSampler : register(s1, space2);
Texture2D<float4> eyesTableTexture : register(t2, space2);
SamplerState eyesTableSampler : register(s2, space2);
Texture2D<float4> eyesIndexTexture : register(t3, space2);
SamplerState eyesIndexSampler : register(s3, space2);

// The pictures' own numbers (black_hole_eyes.py): eight eyes by three times drawn in the upper part, the rest for the
// dim ones behind; the panoramas from straight up to this far under the horizon.
static const float2 kEyeCell = float2(1.0f / 8.0f, 0.2f);
static const float kBehindFrom = 0.6f;
static const float kPanorama = 102.0f;
// Before the first of them, in doublings of their clock.
static const float kFirstEye = 8.5f;
// The clock of what repeats, in seconds, as the round's time is up.
static const float kTimeUp = 40.0f;

float Bytes(float2 v)
{
    return (v.x * 255.0f * 256.0f + v.y * 255.0f) / 65535.0f;
}

// A part of the picture of the drawn eyes, at 0 to 1 of its cell and never of the next one, whatever the mip level.
float4 EyePicture(float2 corner, float2 at, float level)
{
    const float2 keep = max(exp2(level) / float2(320.0f, 256.0f), 0.006f);
    return eyesTexture.SampleLevel(eyesSampler, corner + kEyeCell * clamp(at, keep, 1.0f - keep), level);
}

// Along an eye's own axes, from upright ones.
float2 EyeTurned(float2 upright, bool flipped, float turn)
{
    if (flipped) upright.x = -upright.x;
    return float2(cos(turn) * upright.x + sin(turn) * upright.y, -sin(turn) * upright.x + cos(turn) * upright.y);
}

// One eye's light, 0 to 1, of red, green and blue. seconds: of the eyes' clock; left: how often it has still to double; pixel: degrees.
float3 EyeLight(float eye, float3 direction, float3 hole, float seconds, float left, float pixel)
{
    float2 size;
    eyesTableTexture.GetDimensions(size.x, size.y);
    const float v = (eye - 0.5f) / size.y;
    const float4 row0 = eyesTableTexture.SampleLevel(eyesTableSampler, float2(0.125f, v), 0.0f);
    const float4 row1 = eyesTableTexture.SampleLevel(eyesTableSampler, float2(0.375f, v), 0.0f);
    const float4 row2 = eyesTableTexture.SampleLevel(eyesTableSampler, float2(0.625f, v), 0.0f);
    const float4 row3 = eyesTableTexture.SampleLevel(eyesTableSampler, float2(0.875f, v), 0.0f);
    const float3 middle = normalize(float3(Bytes(row0.xy), Bytes(row0.zw), Bytes(row1.xy)) * 2.0f - 1.0f);
    const float halfWidth = Bytes(row1.zw) * 16.0f;
    const float2 own = row3.zw;

    // It opens when its turn has come and the hole's edge has gone past all of it.
    const float turnCome = (Bytes(row2.zw) * 10.0f - left) / max(row3.x * 2.0f, 0.001f);
    const float past = radius - 0.8f - acos(clamp(dot(middle, hole), -1.0f, 1.0f)) / kDegree - 1.1f * halfWidth;
    const float opening = min(turnCome, past / 7.0f);
    // The dark cracks: first a hair of a line, all of it at once; it splits up and down, the pupil in it; only when it is
    // wide open do the lashes grow and the blood run. They shut the same way backwards.
    const float stage = min(opening, 1.0f - eyes_shut);
    if (stage <= 0.0f) return float3(0.0f, 0.0f, 0.0f);

    // On it, 1 is half its width: seen upright, then in its own turn.
    const float3 right = normalize(float3(middle.z, 0.0f, -middle.x));
    const float2 seen = float2(dot(direction, right), dot(direction, cross(middle, right))) / (kDegree * halfWidth);
    const float kindAndFlip = round(row3.y * 255.0f);
    const float kind = fmod(kindAndFlip, 8.0f);
    const bool flipped = kindAndFlip >= 8.0f;
    const float turn = Bytes(row2.xy) * 8.0f - 4.0f;

    // Shut for about a sixth of a second every 2 to 6 seconds, low on the eye, where the blood is. Once
    // they look at the viewer none does: one that is shut just then opens, and none begins after it.
    const float every = 2.0f + 4.0f * own.y;
    const float since_last = frac(seconds / every + own.x) * every;
    const float blink = seconds - since_last + 0.03f > kTimeUp ? 1.0f : smoothstep(0.0f, 0.09f, abs(since_last - 0.12f));
    const float open = smoothstep(0.25f, 0.7f, stage);
    const float lashes = max(smoothstep(0.7f, 1.0f, stage), 0.01f);

    const float level = clamp(log2(100.0f / halfWidth * pixel), 0.0f, 4.0f);
    const float2 corner = float2(kind, floor(frac((eyes_still > 0.5f ? 0.0f : seconds * 2.0f) + own.x) * 3.0f)) * kEyeCell;

    // As it shakes it is drawn three times, its red one way, its green the other and its blue between: at a new place 20
    // times a second, the pupil further than the lids. Only places change, so that the whole does not flicker.
    const float far_apart = eyes_shake * eyes_split;
    const int3 now = int3(int(eye), eyes_still > 0.5f ? 0 : int(floor(seconds * 20.0f)), 0);
    const float2 jump = (float2(HashAt(now), HashAt(now + int3(0, 0, 1))) * 2.0f - 1.0f) * far_apart * 0.5f;
    // A small eye's more of its own size, so that its colours are seen apart too.
    const float apart = far_apart * (0.75f + 0.5f * HashAt(now + int3(0, 0, 2))) * (1.0f + 1.0f / halfWidth);
    const float3 strength = float3(1.0f, smoothstep(0.05f, 0.5f, eyes_shake).xx);
    float3 sum = float3(0.0f, 0.0f, 0.0f);
    [loop]
    for (int colour = 0; colour < (far_apart > 0.0f ? 3 : 1); ++colour)
    {
        const float side = colour == 0 ? -1.0f : colour == 1 ? 1.0f : 0.0f;
        const float2 moved = jump + side * apart * float2(0.86f, 0.5f);
        const float2 upright = seen - moved;
        const float2 at = EyeTurned(upright, flipped, turn);
        // The picture has the lids wide open: they move by where they are read, the lashes with them.
        const float bow = 1.0f - at.x * at.x;
        const float wideUpper = 0.57f * bow * (1.0f + 0.16f * at.x);
        const float wideLower = -0.40f * bow * (1.0f - 0.18f * at.x);
        const float upper = lerp(lerp(0.05f * bow, wideUpper, open), -0.10f * wideUpper, open * (1.0f - blink));
        const float lower = lerp(lerp(0.05f * bow, wideLower, open), 0.45f * wideLower, open * (1.0f - blink));
        const bool above = 2.0f * at.y > upper + lower;
        float off = (above ? at.y - upper : lower - at.y) / lerp(0.3f, 1.0f, open);
        if (off > 0.06f) off = 0.06f + (off - 0.06f) / lashes;

        float light = 0.0f;
        const float2 onLids = float2((at.x + 1.6f) / 3.2f, (1.45f - (above ? wideUpper + off : wideLower - off)) / 2.4f);
        if (all(onLids > 0.0f) && all(onLids < 1.0f))
            light = EyePicture(corner, onLids, level).r * smoothstep(0.0f, 0.12f, stage);

        const float between = smoothstep(lower, lower + 0.05f, at.y) * smoothstep(-upper, -upper + 0.05f, -at.y) * step(abs(at.x), 1.0f);
        if (between > 0.0f)
        {
            // Looking about it looks aside, the pupil (0.2 at most) clear of the middle: only all at once do they look at the viewer.
            const float glance = floor(seconds * (0.5f + 0.5f * own.y) + own.x * 7.0f);
            const float way = 2.0f * kPi * frac(own.x * 13.7f + glance * 0.618f);
            const float aside = cos(way) < 0.0f ? -0.25f + 0.07f * cos(way) : 0.25f + 0.07f * cos(way);
            const float2 onIris = at - float2(aside, 0.055f * sin(way)) * (1.0f - eyes_stare) - EyeTurned(1.7f * moved, flipped, turn);
            if (kind == 2.0f || kind == 5.0f || kind == 7.0f) light = max(light, 0.14f * between);
            if (all(abs(onIris) < 0.5f))
                light = max(light, between * EyePicture(corner, float2(0.5f + onIris.x, 0.5f - onIris.y), min(level + 1.5f, 4.0f)).g);
        }

        // The blood runs down: no more of the picture than has run.
        const float since = saturate((4.96f - left) / 4.2f);
        const float flow = smoothstep(0.9f, 1.0f, stage) * smoothstep(0.6f * own.y, 0.6f * own.y + 0.4f, since * since);
        const float2 onBlood = float2(0.5f + 0.5f * (flipped ? -upright.x : upright.x), (0.2f - upright.y) / 2.4f);
        if (kind < 3.0f && flow > 0.02f && all(onBlood > 0.0f) && all(onBlood < 1.0f))
        {
            const float end = -0.25f - 1.75f * flow;
            light = max(light, EyePicture(corner, onBlood, level).b * smoothstep(end, end + 0.06f, upright.y));
        }
        sum[colour] = light * light * strength[colour];
    }
    return sum;
}

// The light of what is in the hole, theta degrees from its middle.
float3 InTheHole(float3 direction, float3 hole, float theta, float pixel)
{
    const float left = -log2(max(eyes, 1e-6f));
    const float2 at = float2(atan2(direction.x, direction.z) / (2.0f * kPi) + 0.5f, (90.0f - asin(clamp(direction.y, -1.0f, 1.0f)) / kDegree) / kPanorama);
    if (left > kFirstEye || at.y >= 1.0f) return float3(0.0f, 0.0f, 0.0f);
    // For what repeats alone (blinks, glances, the unsteady hand): as skies.json has it now, 2 s to double, 43.92 s as it is 1.
    const float seconds = 43.92f - 2.0f * left;

    // The dim ones behind come slowly, up to the hole's edge.
    const float come = smoothstep(0.0f, 1.0f, pow(saturate((7.62f - left) / 4.63f), 1.5f)) * (1.0f - smoothstep(0.3f, 1.0f, eyes_shut));
    const float behind = eyesTexture.SampleLevel(eyesSampler, float2(at.x, lerp(kBehindFrom, 1.0f, clamp(at.y, 0.002f, 0.998f))), 0.0f).r;

    const float4 owners = eyesIndexTexture.SampleLevel(eyesIndexSampler, at, 0.0f);
    const float first = round(Bytes(owners.xy) * 65535.0f);
    const float second = round(Bytes(owners.zw) * 65535.0f);
    float3 light = float3(0.0f, 0.0f, 0.0f);
    if (first > 0.0f) light = EyeLight(first, direction, hole, seconds, left, pixel);
    if (second > 0.0f) light = max(light, EyeLight(second, direction, hole, seconds, left, pixel));
    return float3(0.085f, 0.0006f, 0.0004f) * (behind * behind * come * (1.0f - 0.8f * max(light.r, max(light.g, light.b))) * smoothstep(0.0f, 2.0f, radius - edge - theta))
         + float3(1.75f, 0.9f, 1.75f) * light;
}

// The sky's light (linear, of the picture's scale) along a world direction. pixel: its width there, degrees.
float3 SkyLight(float3 direction, float pixel)
{
    const float2 at = float2(yaw, elevation) * kDegree;
    const float3 hole = float3(cos(at.y) * sin(at.x), sin(at.y), cos(at.y) * cos(at.x));
    const float3 up = normalize(float3(0.0f, 1.0f, 0.0f) - hole * hole.y);
    const float3 right = cross(up, hole);
    const float theta = acos(clamp(dot(direction, hole), -1.0f, 1.0f)) / kDegree;
    const float phi = atan2(dot(direction, right), dot(direction, up));
    const float height = asin(clamp(direction.y, -1.0f, 1.0f)) / kDegree;
    const float hazed = haze * exp(-max(height, 0.0f) / haze_height);
    // Nothing of the sky is seen within the hole.
    if (radius > 0.0f && theta <= radius - edge) return max(lerp(InTheHole(direction, hole, theta, pixel), haze_color, hazed), 0.0f);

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
    light = lerp(light, haze_color, hazed);
    return max(light, 0.0f);
}

float4 main(Mesh3DVarying input) : SV_Target0
{
    const GpuView view = viewBuffer[0];
    const float3 direction = normalize(input.worldPosition - view.cameraPositionExposure.xyz);
    const float pixel = max(length(ddx(direction)), length(ddy(direction))) / kDegree;
    const float3 light = SkyLight(direction, pixel) * brightness * view.cameraPositionExposure.w;
#if GYO_TARGET_LINEAR
    return float4(light, 1.0f);
#else
    // As the Engine's sky: graded, tonemapped and encoded here (render's skybox.frag.hlsl).
    return float4(LinearToSrgb(ToneMapping(view.counts.z, light, view.grading)), 1.0f);
#endif
}

#endif
