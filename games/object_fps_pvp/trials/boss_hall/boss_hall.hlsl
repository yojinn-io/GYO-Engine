// The look trial of a round hall of stacked monitors (v8-product-pvp-boss-hall-trial). One shader for all of it: which part
// a vertex is of is in its tangent (hall.hpp writes it), so the hall is a few meshes that never change, and only the
// parameters do. What a screen shows is worked out here from its own number and the time, not kept anywhere.
#include "Mesh3D.hlsli"

cbuffer Hall : GYO_MATERIAL_PARAMETERS_REGISTER
{
    float4 glow_a;     // how much the screens give, of each eighth of the wall, from +X by +Z round
    float4 glow_b;
    float3 middle;     // the hall's, on the floor
    float seconds;
    float bar;         // how far the eyes have come round the wall: 0 to 100
    float phase;       // 0 each screen shows what it likes, 1 the bar, 2 all of them eyes
    float stare;       // 1: the eyes look at the viewer
    float shake;       // 1: their red, green and blue jump apart
    float lamp;        // the light over the middle
    float doll;        // 1: the thing drawn is the doll, texture 0 its skin; 0: the hall, texture 0 the sky's eyes
    float split;       // how far the three colours are always apart, in half widths of an eye
    float brightness;  // of the screens
    float3 shares;     // of the screens that are an eye, snow, a dull glow while each shows what it likes
    float shortest;    // ... and for how long each does: from this, up to longer more
    float longer;
    float radius;      // the hall's
    float top;         // how high the heap goes
    float roof;
    float lit;         // how much of the hall is on: 0 none of it
    float scan;        // the front of the red eyes that go round the dark wall, 0 to 100 and more; 0 none
    float scan_wide;
    float3 tint;       // of what the screens throw
    float shut;        // how far what shuts the way in has come, where it is on
    float4 way;        // the way in (numbers.hpp): half its width, its corner, how far a player begins from it, its length
    float alarm;       // 1: it comes down; front: how far along it has; reach: how far its screens are red
    float front;
    float reach;
    float collapses;   // 1: what shuts it is the last that comes down; 0: it falls by itself, and is on
    float seen;        // how much of all is seen
};

#ifdef GYO_STAGE_VERTEX

Mesh3DVarying VertexMain(Mesh3DVertex input)
{
    Mesh3DVarying output = Mesh3DVaryingOf(input);
    output.worldTangent = input.tangent;
    return output;
}

#else

#include "Color.hlsli"
#include "Lighting.hlsli"
#include "Tonemapping.hlsli"

static const float kPi = 3.14159265358979f;
static const int kScreen = 0;
static const int kFront = 1;
static const int kCase = 2;
static const int kFloor = 3;
static const int kDark = 4;
// As the sky's (black_hole_sky.hlsl): eight eyes by three times drawn.
static const float2 kEyeCell = float2(1.0f / 8.0f, 0.2f);

float HashAt(int3 at)
{
    uint h = asuint(at.x) * 374761393u + asuint(at.y) * 668265263u + asuint(at.z) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return float(h) / 4294967295.0f;
}
float Own(int seed, int which) { return HashAt(int3(seed, which, 7)); }

float4 EyePicture(float2 corner, float2 at, float level)
{
    const float2 keep = max(exp2(level) / float2(320.0f, 256.0f), 0.006f);
    return meshTexture.SampleLevel(meshSampler, corner + kEyeCell * clamp(at, keep, 1.0f - keep), level);
}

// heap.hpp's AlongTheWay.
float AlongTheWay(float3 at)
{
    const float2 from = at.xz - middle.xz;
    const float outwards = -radius - from.y;
    if (outwards < way.y) return way.w - outwards;
    if (from.x > way.x) return way.z - from.x;
    return way.z - way.x + atan2(way.x - from.x, max(outwards - way.y, 0.0001f)) / (kPi / 2.0f) * 2.0f * way.x;
}
// The red of the screens of the way in before they come down: slow, two a second. 0: it is not one of those now.
static const float3 kAlarm = float3(1.0f, 0.045f, 0.025f);
float AlarmOf(float along) { return alarm > 0.5f && along > front && along < reach ? 0.22f + 0.78f * (0.5f + 0.5f * sin(seconds * 4.0f * kPi)) : 0.0f; }

// What a screen shows now: x an eye, y snow, z a dull glow (each how bright).
float3 ShownBy(int seed, float place, float asleep)
{
    if (asleep > 1.5f) return float3(0.0f, 0.0f, 0.0f);
    const bool gate = place < -38.5f;
    if (place < -5.0f && !(gate && collapses < 0.5f))
    {
        const float along = -10.0f - place;
        if (along < front) return float3(0.0f, !gate && HashAt(int3(seed, int(floor(seconds * 9.0f)), 4)) < 0.03f ? 0.5f : 0.0f, 0.0f);
        if (AlarmOf(along) > 0.0f || gate) return float3(0.0f, 0.0f, 0.0f);
        // Few of them are on before.
        const float turn = floor(seconds / (shortest + Own(seed, 2) * longer) + Own(seed, 3) * 9.0f);
        const float what = HashAt(int3(seed, int(turn), 2));
        return float3(0.0f, what < 0.07f ? 0.55f : 0.0f, what > 0.9f ? 0.7f : 0.0f);
    }
    const bool always = place < -0.5f;  // in the way in: on while the hall is dark
    if (always && !gate && front > way.z - 1.0f) return float3(0.0f, 0.0f, 0.0f);
    if (!always && scan > 0.0f)
    {
        const float past = (scan - place + (Own(seed, 4) - 0.5f) * 1.5f) / scan_wide;
        return float3(past > 0.0f && past < 1.0f ? smoothstep(0.0f, 0.08f, past) * (1.0f - past * past) : 0.0f, 0.0f, 0.0f);
    }
    if (!always && Own(seed, 11) >= lit) return float3(0.0f, 0.0f, 0.0f);
    if (phase > 1.5f) return float3(1.0f, 0.0f, 0.0f);
    if (phase > 0.5f)
    {
        const float past = bar - place + (Own(seed, 4) - 0.5f) * 1.1f;
        if (past > 1.6f) return float3(1.0f, 0.0f, 0.0f);
        if (past > 0.0f) return float3(0.0f, 1.0f, 0.0f);
        return float3(0.0f, HashAt(int3(seed, int(floor(seconds * 5.0f)), 1)) < 0.02f ? 0.35f : 0.0f, 0.0f);
    }
    if (asleep > 0.5f) return float3(0.0f, 0.0f, 0.0f);
    const float every = shortest + Own(seed, 2) * longer;
    const float now = seconds + Own(seed, 3) * 9.0f;
    const float turn = floor(now / every);
    const float since = now - turn * every;
    if (since < 0.13f) return float3(0.0f, 0.8f, 0.0f);
    const float what = HashAt(int3(seed, int(turn), 2));
    if (what < shares.x) return float3(since < 0.25f ? 0.6f : 1.0f, 0.0f, 0.0f);
    if (always || what < shares.x + shares.y) return float3(0.0f, 0.7f, 0.0f);
    if (what < shares.x + shares.y + shares.z) return float3(0.0f, 0.0f, 0.6f);
    return float3(0.0f, 0.0f, 0.0f);
}

// The sky's eye at the end of a round: drawn three times, red, green and blue, each at its own place; white where they meet.
float3 EyeOn(int seed, float2 seen, float2 towards, float pixel)
{
    const float2 own = float2(Own(seed, 5), Own(seed, 6));
    const float kind = floor(Own(seed, 7) * 7.99f);
    const float every = 2.0f + 4.0f * own.y;
    const float since = frac(seconds / every + own.x) * every;
    const float blink = phase > 1.5f || scan > 0.0f ? 1.0f : smoothstep(0.0f, 0.09f, abs(since - 0.12f));
    const float level = clamp(log2(100.0f * pixel), 0.0f, 4.0f);
    const float2 corner = float2(kind, floor(frac(seconds * 2.0f + own.x) * 3.0f)) * kEyeCell;
    const int now = int(floor(seconds * 20.0f));
    const float apart = split + 0.05f * shake;
    const float glance = floor(seconds * (0.5f + 0.5f * own.y) + own.x * 7.0f);
    const float way = 2.0f * kPi * frac(own.x * 13.7f + glance * 0.618f);
    const float2 aside = lerp(float2(cos(way) < 0.0f ? -0.25f + 0.07f * cos(way) : 0.25f + 0.07f * cos(way), 0.055f * sin(way)), towards, stare);
    float3 sum = float3(0.0f, 0.0f, 0.0f);
    [loop]
    for (int colour = 0; colour < 3; ++colour)
    {
        const float side = colour == 0 ? -1.0f : colour == 1 ? 1.0f : 0.0f;
        const float2 jump = (float2(HashAt(int3(seed, now, 10 + colour)), HashAt(int3(seed, now, 20 + colour))) - 0.5f) * 0.09f * shake;
        const float2 moved = side * apart * float2(0.86f, -0.4f) + jump;
        const float2 at = seen - moved;
        const float bow = 1.0f - at.x * at.x;
        const float wideUpper = 0.57f * bow * (1.0f + 0.16f * at.x);
        const float wideLower = -0.40f * bow * (1.0f - 0.18f * at.x);
        const float upper = lerp(wideUpper, -0.10f * wideUpper, 1.0f - blink);
        const float lower = lerp(wideLower, 0.45f * wideLower, 1.0f - blink);
        const bool above = 2.0f * at.y > upper + lower;
        const float off = above ? at.y - upper : lower - at.y;
        float light = 0.0f;
        const float2 onLids = float2((at.x + 1.6f) / 3.2f, (1.45f - (above ? wideUpper + off : wideLower - off)) / 2.4f);
        if (all(onLids > 0.0f) && all(onLids < 1.0f)) light = EyePicture(corner, onLids, level).r;
        const float between = smoothstep(lower, lower + 0.05f, at.y) * smoothstep(-upper, -upper + 0.05f, -at.y) * step(abs(at.x), 1.0f);
        if (between > 0.0f)
        {
            const float2 onIris = at - aside - 1.7f * jump;
            if (kind == 2.0f || kind == 5.0f || kind == 7.0f) light = max(light, 0.14f * between);
            if (all(abs(onIris) < 0.5f)) light = max(light, between * EyePicture(corner, float2(0.5f + onIris.x, 0.5f - onIris.y), min(level + 0.8f, 4.0f)).g);
        }
        sum[colour] = light * light;
    }
    return sum;
}

// What the screens in the way in throw: those at its corner, and those that shut it.
float3 WayInAt(float3 at, float3 normal)
{
    const float3 corner = middle + float3(-0.9f, 1.3f, -radius - 7.2f) - at;
    const float3 gate = middle + float3(0.0f, 1.8f, 1.2f - radius) - at;
    const float a = dot(corner, corner);
    const float b = dot(gate, gate);
    const float facingA = saturate((dot(normal, corner) / sqrt(a) + 0.3f) / 1.3f);
    const float facingB = saturate((dot(normal, gate) / sqrt(b) + 0.3f) / 1.3f);
    // The corner's does not come round the corner into the hall.
    const float along = AlongTheWay(at);
    const float within = smoothstep(0.4f, -0.4f, at.z - middle.z + radius);
    const float red = alarm > 0.5f ? AlarmOf(front + 0.01f) * smoothstep(reach + 5.0f, reach - 1.0f, along) * smoothstep(front - 2.5f, front, along) : 0.0f;
    const float up = 0.75f + 0.25f * normal.y;
    return within * up * (float3(0.86f, 0.90f, 1.0f) * 0.055f + kAlarm * 0.75f * red)
         + float3(0.86f, 0.90f, 1.0f) * (0.9f * (front > way.z - 1.0f ? 0.0f : 1.0f) * facingA / (1.0f + 0.10f * a) * smoothstep(3.0f, -2.0f, at.z - middle.z + radius) + 0.9f * shut * facingB / (1.0f + 0.12f * b));
}

// The light the screens throw into the hall: eight lights before the wall, each as bright as its eighth of it.
float3 GlowAt(float3 at, float3 normal, float wrapped)
{
    float sum = 0.0f;
    for (int i = 0; i < 8; ++i)
    {
        const float turn = (float(i) + 0.5f) * kPi / 4.0f;
        const float3 towards = middle + float3(cos(turn) * radius * 0.88f, top * 0.46f, sin(turn) * radius * 0.88f) - at;
        const float far2 = dot(towards, towards);
        const float facing = saturate((dot(normal, towards) / sqrt(far2) + wrapped) / (1.0f + wrapped));
        sum += (i < 4 ? glow_a[i] : glow_b[i - 4]) * facing / (1.0f + 3.5f * far2 / (radius * radius));
    }
    return tint * sum + WayInAt(at, normal);
}

// The lamp over the middle: a cone down, warm.
float3 LampAt(float3 at, float3 normal)
{
    const float3 towards = middle + float3(0.0f, roof - 2.0f, 0.0f) - at;
    const float far2 = dot(towards, towards) / ((roof - 2.0f) * (roof - 2.0f));  // 1 on the floor
    const float3 way = normalize(towards);
    return float3(1.0f, 0.82f, 0.62f) * (lamp * saturate(dot(normal, way)) * smoothstep(0.86f, 0.97f, way.y) * 0.306f / far2);
}

float4 main(Mesh3DVarying input) : SV_Target0
{
    const GpuView view = viewBuffer[0];
    const float3 at = input.worldPosition;
    const float3 eye = view.cameraPositionExposure.xyz;
    const float3 normal = normalize(input.worldNormal);
    const float3 away = normalize(at - eye);
    const float2 uv = input.uv;
    const float pixel = max(length(ddx(uv)), length(ddy(uv)));
    const float3 stepX = ddx(at);
    const float3 stepY = ddy(at);
    const float2 uvX = ddx(uv);
    const float2 uvY = ddy(uv);
    float3 light = float3(0.0f, 0.0f, 0.0f);

    if (doll > 0.5f)
    {
        const float3 skin = meshTexture.Sample(meshSampler, uv).rgb;
        const float3 low = float3(0.010f, 0.010f, 0.012f) * (1.0f + normal.y) * lit;
        const float rim = pow(1.0f - saturate(-dot(normal, away)), 3.0f);
        light = skin * (low + GlowAt(at, normal, 0.35f) * 0.95f + LampAt(at, normalize(normal + float3(0.0f, 0.9f, 0.0f)))) + GlowAt(at, normal, 0.6f) * rim * 0.05f;
    }
    else
    {
        const int seed = int(round(input.worldTangent.x));
        const float place = input.worldTangent.y;
        const int code = int(round(input.worldTangent.z));
        const int part = code % 8;
        const float asleep = float(code / 8);
        const float aspect = input.worldTangent.w;
        // The heap is darker the higher it goes, and between its monitors.
        const float high = saturate(1.25f - at.y / (1.43f * top));
        if (part == kFloor)
        {
            const float2 from = at.xz - middle.xz;
            const float far = length(from);
            // Worn boards: the wall's light lies on them as on old lacquer.
            const float3 mirrored = reflect(away, float3(0.0f, 1.0f, 0.0f));
            const float2 flat = mirrored.xz;
            const float a = max(dot(flat, flat), 0.0001f);
            const float b = dot(from, flat);
            const float reach = (-b + sqrt(max(b * b + a * (radius * radius - far * far), 0.0f))) / a;
            const float2 hit = from + flat * reach;
            const float turn = frac(atan2(hit.y, hit.x) / (2.0f * kPi) + 1.0f) * 8.0f - 0.5f;
            const int one = int(floor(turn + 8.0f)) % 8;
            const int two = (one + 1) % 8;
            const float wall = lerp(one < 4 ? glow_a[one] : glow_b[one - 4], two < 4 ? glow_a[two] : glow_b[two - 4], smoothstep(0.0f, 1.0f, frac(turn + 8.0f)));
            const float fresnel = 0.05f + 0.95f * pow(1.0f - saturate(-away.y), 5.0f);
            const float board = frac(at.x * 2.2f);
            const float worn = 0.75f + 0.25f * HashAt(int3(int(floor(at.x * 2.2f)), int(floor(at.z * 0.35f + 7.3f * HashAt(int3(int(floor(at.x * 2.2f)), 3, 3)))), 5));
            const float seam = smoothstep(0.0f, 0.03f + 2.2f * pixel, board) * smoothstep(1.0f, 0.97f - 2.2f * pixel, board);
            const float under = smoothstep(0.12f * top, 0.45f * top, far);
            const float3 wood = float3(0.055f, 0.030f, 0.022f) * worn * (0.4f + 0.6f * seam);
            light = wood * (GlowAt(at, normal, 0.0f) * 0.9f + LampAt(at, normal) + 0.03f * lit) * (0.25f + 0.75f * under)
                  + tint * wall * fresnel * worn * (0.4f + 0.6f * seam) * (0.3f + 0.7f * under) * smoothstep(0.92f * top, 0.2f * top, reach * mirrored.y) * 0.35f;
        }
        else if (part == kDark)
        {
            light = float3(0.0055f, 0.005f, 0.006f) * (0.15f * lit + GlowAt(at, normal, 0.2f)) + 0.030f * WayInAt(at, normal);
        }
        else
        {
            const float3 shown = ShownBy(seed, place, asleep);
            const float tone = 0.6f + 0.6f * Own(seed, 8);
            const int make = int(Own(seed, 9) * 3.99f);
            const float3 plastic = (make == 0 ? float3(0.24f, 0.21f, 0.15f) : make == 1 ? float3(0.13f, 0.13f, 0.14f) : make == 2 ? float3(0.055f, 0.045f, 0.036f) : float3(0.30f, 0.26f, 0.19f)) * tone;
            const float3 around = (GlowAt(at, normal, 0.35f) * 0.45f + 0.016f * lit) * high;
            const float alarmed = asleep < 1.5f && place < -5.0f && collapses > 0.5f ? AlarmOf(-10.0f - place) * (Own(seed, 12) < 0.8f ? 1.0f : 0.0f) : 0.0f;
            const bool red = scan > 0.0f && place > -0.5f;
            const float3 shine = alarmed > 0.0f ? kAlarm : red ? tint : float3(1.0f, 1.0f, 1.0f);
            const float own = shown.x * 0.35f + shown.y * 0.30f + shown.z * 0.08f + alarmed * 0.5f;
            if (part == kCase)
            {
                light = plastic * (around * 0.55f + LampAt(at, normal));
            }
            else if (part == kFront)
            {
                // Its own screen's light on the frame, more the nearer; two knobs and a lamp under it.
                const float2 outside = max(abs(uv - float2(0.0f, 0.08f)) - float2(0.78f, 0.74f), 0.0f);
                light = plastic * (around + shine * (own * exp(-length(outside) * 9.0f) * 0.8f));
                if (pixel < 0.05f)
                {
                    const float knob = min(length((uv - float2(0.60f, -0.84f)) * float2(1.0f, aspect)), length((uv - float2(0.76f, -0.84f)) * float2(1.0f, aspect)));
                    light *= 1.0f - 0.65f * smoothstep(0.055f + pixel, 0.055f, knob) * smoothstep(0.03f, 0.045f, knob);
                    const float power = length((uv - float2(-0.78f, -0.84f)) * float2(1.0f, aspect));
                    if (asleep < 0.5f && (place < -0.5f || Own(seed, 11) < lit)) light += float3(0.5f, 0.02f, 0.01f) * smoothstep(0.022f + pixel, 0.016f, power);
                }
            }
            else
            {
                // The glass: uv -1 to 1 across it. The picture's own right and up in the world, for where the viewer is.
                const float area = uvX.x * uvY.y - uvX.y * uvY.x;
                const float3 right = normalize((stepX * uvY.y - stepY * uvX.y) * (area < 0.0f ? -1.0f : 1.0f));
                const float3 up = normalize((stepY * uvX.x - stepX * uvY.x) * (area < 0.0f ? -1.0f : 1.0f));
                const float2 towards = clamp(float2(dot(-away, right), dot(-away, up)) * float2(0.30f, 0.16f), float2(-0.25f, -0.12f), float2(0.25f, 0.12f));
                const float2 q = abs(uv);
                const float corner = length(max(q - 0.82f, 0.0f)) / 0.18f;
                const float inside = smoothstep(1.0f + 6.0f * pixel, 1.0f - 6.0f * pixel, corner);
                const float round = saturate(1.05f - 0.35f * dot(uv, uv) * 0.5f);
                const float rows = 1.0f - 0.35f * (0.5f + 0.5f * sin(uv.y * 190.0f)) * saturate(1.0f - pixel * 60.0f);
                float3 picture = float3(0.0f, 0.0f, 0.0f);
                if (shown.x > 0.0f)
                {
                    picture = EyeOn(seed, float2(uv.x * 1.22f, uv.y * 1.22f * aspect + 0.05f), towards, pixel * 1.22f) * float3(1.75f, 1.6f, 1.75f) * shown.x + float3(0.0035f, 0.0035f, 0.005f);
                    // One eye in red: the brightest of the three it is drawn in.
                    if (red) picture = tint * (1.5f * max(picture.r, max(picture.g, picture.b)));
                }
                if (shown.y > 0.0f)
                {
                    // Snow, its grains never under a pixel: it greys with distance instead of sparkling.
                    const float grains = 46.0f;
                    const float grain = HashAt(int3(int(floor(uv.x * grains)), int(floor(uv.y * grains * aspect)), seed + int(floor(seconds * 24.0f)) * 131));
                    const float seen = lerp(grain * grain * grain, 0.25f, saturate(pixel * grains * 0.7f));
                    picture = float3(0.80f, 0.86f, 1.0f) * seen * 0.55f * shown.y;
                }
                picture += float3(0.018f, 0.026f, 0.034f) * shown.z;
                // A tube all in red, brighter in its middle.
                picture += kAlarm * (alarmed * (0.9f - 0.45f * saturate(dot(uv, uv) * 0.6f)));
                // What the dark glass mirrors: the room's light and the lamp.
                const float3 bulged = normalize(normal + (right * uv.x + up * uv.y * aspect) * 0.22f);
                const float3 back = reflect(away, bulged);
                const float sheen = pow(saturate(dot(back, normalize(middle + float3(0.0f, 9.0f, 0.0f) - at))), 60.0f) * 0.05f * lamp;
                light = picture * brightness * rows * round * lerp(0.55f, 1.0f, high) + (float3(0.004f, 0.0045f, 0.005f) * lit + GlowAt(at, bulged, 0.2f) * 0.010f + sheen) * high;
                light = lerp(plastic * around * 0.3f, light, inside);
            }
        }
    }
    light *= seen;
#if GYO_TARGET_LINEAR
    return float4(light, 1.0f);
#else
    return float4(LinearToSrgb(ToneMapping(view.counts.z, light, view.grading)), 1.0f);
#endif
}

#endif
