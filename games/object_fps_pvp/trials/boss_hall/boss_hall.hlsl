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
    float bar;         // how far the white eyes have come, from where the red ones met back to the way in, on each side: there at 50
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
    float scan;        // how far from the way in the red eyes have come on each side of the dark wall: they meet at 50; 0 none
    float scan_wide;
    float3 tint;       // of what the screens throw
    float shut;        // how far what shuts the way in has come, where it is on
    float4 rooms;      // before it, in a row (numbers.hpp): from the last one's door to the hall's wall, how deep each is, how many, half their width
    float4 open_a;     // how far each one's far door is open
    float4 open_b;
    float3 door;       // a panel's width, how high they are; the rooms' ceiling
    float front;       // how far along the rooms the red eyes have come; far before them: there are none
    float tail;        // ... and up to where there are none any more
    float room_lamp;   // how bright their lamps are
    float seen;        // how much of all is seen
    float4 lantern;    // by each door ahead: aside from the middle, before the door, half the width, the height
    float3 lanterns;   // how bright; the last ones times this; and their height times this
    float3 mouth;      // the two past the last door: aside from the way, past it, how bright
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
static const int kWall = 5;
static const int kCeiling = 6;
static const int kDoor = 7;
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

// As numbers.hpp's AlongTheRooms.
float AlongTheRooms(float3 at) { return at.z - middle.z + radius + rooms.x + rooms.z * rooms.y; }
static const float3 kRed = float3(1.0f, 0.045f, 0.025f);
// How far the red eyes have to come to a place: along the rooms and under the heap, and from the wall on out of the way in to every side.
float WayTo(float3 at)
{
    const float along = AlongTheRooms(at);
    const float wall = rooms.z * rooms.y + rooms.x;
    return along <= wall ? along : wall + length(float2(max(abs(at.x - middle.x) - 1.9f, 0.0f), along - wall));
}
// How much a screen is of the red eyes on the wall: they come from the way in to both sides, as high as it is.
float RedOn(int seed, float place)
{
    if (scan <= 0.0f || place < -0.5f) return 0.0f;
    const float past = (scan - min(place, 100.0f - place) + (Own(seed, 4) - 0.5f) * 1.5f) / scan_wide;
    return past > 0.0f && past < 1.0f ? smoothstep(0.0f, 0.08f, past) * (1.0f - past * past) : 0.0f;
}

// The white eyes that come back: how far past a screen they are. Those that shut the way in are the last.
float Returned(int seed, float place)
{
    const float aside = place < -0.5f ? 0.0f : min(place, 100.0f - place);
    return bar - (50.0f - aside) + (Own(seed, 4) - 0.5f) * 1.1f;
}
// ... and how much of a red eye they have made white: it stays the eye it is.
float Whitened(int seed, float place) { return phase > 0.5f ? smoothstep(0.0f, 2.5f, Returned(seed, place)) : 0.0f; }

// What a screen shows now: x an eye, y snow, z a dull glow (each how bright).
float3 ShownBy(int seed, float place, float asleep)
{
    if (asleep > 1.5f) return float3(0.0f, 0.0f, 0.0f);
    const bool always = place < -0.5f;  // what shuts the way in: on while the hall is dark
    const float red = RedOn(seed, place);
    if (red > 0.0f) return float3(lerp(red, 1.0f, Whitened(seed, place)), 0.0f, 0.0f);
    if (!always && phase < 0.5f && Own(seed, 11) >= lit) return float3(0.0f, 0.0f, 0.0f);
    if (phase > 1.5f) return float3(1.0f, 0.0f, 0.0f);
    if (phase > 0.5f)
    {
        const float past = Returned(seed, place);
        if (past > 1.0f) return float3(1.0f, 0.0f, 0.0f);
        if (past > 0.0f) return float3(0.0f, 1.0f, 0.0f);
        if (!always) return float3(0.0f, HashAt(int3(seed, int(floor(seconds * 5.0f)), 1)) < 0.02f ? 0.35f : 0.0f, 0.0f);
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
float3 EyeOn(int seed, float2 seen, float2 towards, float pixel, float lids)
{
    const float2 own = float2(Own(seed, 5), Own(seed, 6));
    const float kind = floor(Own(seed, 7) * 7.99f);
    const float every = 2.0f + 4.0f * own.y;
    const float since = frac(seconds / every + own.x) * every;
    const float blink = lids * (phase > 1.5f || scan > 0.0f ? 1.0f : smoothstep(0.0f, 0.09f, abs(since - 0.12f)));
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

float DoorOpen(int i) { return i < 0 || i > 6 ? 0.0f : i < 4 ? open_a[i] : open_b[i - 4]; }
float LampOf(int i)
{
    if (float(i) < 0.0f || float(i) >= rooms.z) return 0.0f;
    // It dies as what comes reaches it, and is unsteady before.
    const float off = front - (float(i) + 0.5f) * rooms.y;
    const float unsteady = smoothstep(-5.0f, -1.5f, off) * step(HashAt(int3(i, int(floor(seconds * 14.0f)), 9)), 0.35f);
    return room_lamp * lerp(1.0f, 0.5f, float(i) / (rooms.z - 1.0f)) * (1.0f - 0.65f * unsteady) * (1.0f - smoothstep(-1.2f, -0.6f, off));
}
float LanternOf(int i)
{
    if (i < 0 || float(i) >= rooms.z) return 0.0f;
    // A flame, never quite still: out only when what comes is well past it.
    return lanterns.x * (1.0f - smoothstep(0.8f, 1.6f, front - float(i + 1) * rooms.y)) * (float(i) > rooms.z - 1.5f ? lanterns.y : 1.0f) * (0.95f + 0.05f * sin(seconds * 7.0f + float(i) * 2.0f) * sin(seconds * 3.1f));
}
// How much of a light in room i comes to a place in room here: all of it, or what the door between lets through.
float Through(float3 from, float3 towards, int i, int here)
{
    if (i == here) return 1.0f;
    const float open = door.x * DoorOpen(min(i, here));
    const float plane = float(max(i, here)) * rooms.y;
    const float2 cross = lerp(from.xy, from.xy + towards.xy, (plane - from.z) / towards.z);
    return smoothstep(0.06f, -0.06f, abs(cross.x) - open) * smoothstep(0.06f, -0.06f, cross.y - door.y) * step(0.01f, open);
}
// The rooms' light: each one's lamp and lanterns in it, and through a door that is open into the next.
float3 RoomsAt(float3 at, float3 normal)
{
    const float along = AlongTheRooms(at);
    if (along > rooms.z * rooms.y + 6.0f) return float3(0.0f, 0.0f, 0.0f);
    const float3 from = float3(at.x - middle.x, at.y, along) + normal * 0.03f;
    const int here = int(floor(from.z / rooms.y));
    float sum = 0.0f;
    float low = 0.0f;
    [loop]
    for (int i = here - 1; i <= here + 1; ++i)
    {
        // Past the last door it is dark: no lantern shines there.
        const float flame = float(here) < rooms.z ? LanternOf(i) : 0.0f;
        [loop]
        for (int side = -1; side <= 1 && flame > 0.0f; side += 2)
        {
            const float3 to = float3(float(side) * lantern.x, lantern.w * 0.6f, float(i + 1) * rooms.y - lantern.y) - from;
            const float b = dot(to, to);
            low += flame * Through(from, to, i, here) * saturate((dot(normal, to) / sqrt(b) + 0.35f) / 1.35f) / (0.35f + 1.5f * b);
        }
        const float lit = LampOf(i);
        if (lit <= 0.0f) continue;
        const float3 towards = float3(0.0f, door.z - 0.42f, (float(i) + 0.5f) * rooms.y) - from;
        const float far2 = dot(towards, towards);
        sum += lit * Through(from, towards, i, here) * saturate((dot(normal, towards) / sqrt(far2) + 0.25f) / 1.25f) / (0.6f + 0.55f * far2);
    }
    const float red = smoothstep(front + 4.5f, front - 0.3f, along) * smoothstep(tail - 1.5f, tail + 1.5f, along) * step(-50.0f, front) * step(along, rooms.z * rooms.y + rooms.x);
    return float3(1.0f, 0.70f, 0.40f) * (2.6f * sum + (here >= 0 && float(here) < rooms.z ? 0.05f * LampOf(here) : 0.0f)) + float3(1.0f, 0.60f, 0.27f) * (1.5f * low) + kRed * (0.07f * red);
}
// What comes out of the way in: of the screens that shut it, of the two lanterns past the last door (these only near it), and of the
// red eyes that come through it.
float3 GateAt(float3 at, float3 normal)
{
    float low = 0.0f;
    [loop]
    for (int side = -1; side <= 1 && mouth.z > 0.0f; side += 2)
    {
        const float3 to = middle + float3(float(side) * mouth.x, lantern.w * lanterns.z * 0.6f, mouth.y - radius - rooms.x) - at;
        const float c = dot(to, to);
        low += mouth.z * saturate((dot(normal, to) / sqrt(c) + 0.35f) / 1.35f) / (0.35f + 0.8f * c) * smoothstep(81.0f, 16.0f, c);
    }
    const float3 gate = middle + float3(0.0f, 1.8f, 1.2f - radius) - at;
    const float b = dot(gate, gate);
    const float wall = rooms.z * rooms.y + rooms.x;
    const float red = smoothstep(wall - 4.0f, wall, front) * (1.0f - smoothstep(wall - 6.0f, wall, tail));
    return float3(1.0f, 0.60f, 0.27f) * (1.5f * low) + kRed * (0.8f * red * saturate((dot(normal, gate) / sqrt(b) + 0.3f) / 1.3f) / (1.0f + 0.12f * b)) + float3(0.86f, 0.90f, 1.0f) * (0.9f * shut * saturate((dot(normal, gate) / sqrt(b) + 0.3f) / 1.3f) / (1.0f + 0.12f * b));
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
    return tint * sum + GateAt(at, normal) + RoomsAt(at, normal);
}

// The lamp over the middle: a cone down, warm.
float3 LampAt(float3 at, float3 normal)
{
    const float3 towards = middle + float3(0.0f, roof - 2.0f, 0.0f) - at;
    const float far2 = dot(towards, towards) / ((roof - 2.0f) * (roof - 2.0f));  // 1 on the floor
    const float3 way = normalize(towards);
    return float3(1.0f, 0.82f, 0.62f) * (lamp * saturate(dot(normal, way)) * smoothstep(0.86f, 0.97f, way.y) * 0.306f / far2);
}

// Mats of straw, 1.8 m by 0.9 with a border of cloth along them, two and two turned.
float3 MatsAt(float2 at, float3 away, float pixel)
{
    const float2 block = floor(at / 1.8f);
    const float2 in2 = at - block * 1.8f;
    const bool turned = frac((block.x + block.y) * 0.5f) > 0.25f;
    const float2 q = turned ? in2.yx : in2;
    const float one = floor(q.y / 0.9f);
    const float across = q.y - one * 0.9f;
    const int seed = int(block.x * 31.0f + block.y * 57.0f + one * 13.0f);
    const float2 edge = float2(min(q.x, 1.8f - q.x), min(across, 0.9f - across));
    const float straw = lerp(0.72f + 0.28f * sin(q.y * 2.0f * kPi / 0.016f) * sin(q.x * 2.0f * kPi / 0.045f), 0.72f, saturate(pixel * 160.0f));
    const float patch = 0.82f + 0.18f * HashAt(int3(seed, 1, 1)) + 0.10f * (HashAt(int3(int(floor(q.x * 90.0f)), seed, 2)) - 0.5f) * saturate(1.0f - pixel * 70.0f);
    float3 mat = lerp(float3(0.40f, 0.335f, 0.130f), float3(0.315f, 0.325f, 0.130f), HashAt(int3(seed, 2, 2))) * straw * patch * 1.25f;
    // Straw shines across itself: mats that lie the other way look lighter or darker than their neighbours.
    const float2 look = normalize(away.xz + float2(0.0001f, 0.0f));
    mat *= lerp(0.72f, 1.22f, abs(turned ? look.x : look.y));
    const float border = smoothstep(0.038f + pixel, 0.038f - pixel, edge.y);
    const float seam = smoothstep(0.0f, 0.006f + 1.5f * pixel, min(edge.x, edge.y));
    return lerp(mat, float3(0.030f, 0.052f, 0.036f), border) * (0.62f + 0.38f * seam);
}

float Cloud(float2 at, int which)
{
    const float2 cell = floor(at);
    const float2 f = (at - cell) * (at - cell) * (3.0f - 2.0f * (at - cell));
    const int2 c = int2(cell);
    return lerp(lerp(HashAt(int3(c, which)), HashAt(int3(c + int2(1, 0), which)), f.x), lerp(HashAt(int3(c + int2(0, 1), which)), HashAt(int3(c + int2(1, 1), which)), f.x), f.y);
}
// What comes over the rooms after the player, on a surface: a stain with a ragged edge, and red eyes that open in it. on: where
// it is on the surface, in metres; right, up: those of the eyes on it, for who looks back; ahead: how on goes along the rooms.
float3 Crept(float3 light, float3 away, float along, float2 on, float3 right, float3 up, float2 ahead, float pixel, int surface)
{
    if (front < -50.0f || along > front + 1.5f || along < tail - 1.5f) return light;
    const float ragged = (Cloud(on * 1.3f, surface) - 0.5f) * 1.7f + (Cloud(on * 5.0f, surface + 1) - 0.5f) * 0.5f;
    const float gone = smoothstep(0.35f, 0.0f, along - tail + ragged);
    light = lerp(light, kRed * 0.0025f, 0.94f * smoothstep(0.0f, 0.35f, front - along + ragged) * (1.0f - gone));
    const float2 towards = clamp(float2(dot(-away, right), dot(-away, up)) * float2(0.30f, 0.16f), float2(-0.25f, -0.12f), float2(0.25f, 0.12f));
    [loop]
    for (int layer = 0; layer < 3; ++layer)
    {
        const float2 size = layer == 0 ? float2(0.92f, 0.60f) : layer == 1 ? float2(0.50f, 0.33f) : float2(0.27f, 0.18f);
        float2 at = on / size + float(layer) * float2(3.3f, 1.7f);
        const float row = floor(at.y);
        at.x += HashAt(int3(int(row), layer, surface)) * 5.0f;
        const float2 cell = floor(at);
        const int seed = int(HashAt(int3(int2(cell), surface * 7 + layer)) * 60000.0f) + 1;
        if (Own(seed, 12) > (layer == 0 ? 0.55f : layer == 1 ? 0.45f : 0.35f)) continue;
        const float2 centre = cell + 0.5f + (float2(Own(seed, 13), Own(seed, 14)) - 0.5f) * 0.24f;
        const float2 off = (at - centre) * size;
        // It opens when all of it is under the stain, some sooner.
        const float lids = smoothstep(0.25f, 0.85f, front - along + dot(off, ahead) - Own(seed, 15) * 1.6f) * (1.0f - gone);
        if (lids <= 0.0f) continue;
        const float half = size.x * (0.30f + 0.06f * Own(seed, 16));
        const float lean = (Own(seed, 17) - 0.5f) * 0.7f;
        const float2 seen2 = float2(off.x * cos(lean) + off.y * sin(lean), off.y * cos(lean) - off.x * sin(lean)) / half;
        const float3 eye = EyeOn(seed, seen2, towards, pixel / half, lids);
        light += kRed * (1.35f * max(eye.r, max(eye.g, eye.b)) * smoothstep(0.0f, 0.3f, lids));
    }
    return light;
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
    const float metre = max(length(ddx(at)), length(ddy(at)));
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
            // Mats: the wall's light lies on them dully.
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
            const float along = AlongTheRooms(at);
            const float3 mats = MatsAt(float2(from.x + 2.7f, along), away, metre);
            const float worn = 0.55f + 0.45f * saturate(dot(mats, float3(1.6f, 1.6f, 1.6f)));
            const float under = far < radius ? smoothstep(0.12f * top, 0.45f * top, far) : 1.0f;
            light = mats * (GlowAt(at, normal, 0.0f) * 0.55f + LampAt(at, normal) * 0.45f + 0.010f * lit) * (0.25f + 0.75f * under)
                  + tint * wall * fresnel * worn * (0.3f + 0.7f * under) * smoothstep(0.92f * top, 0.2f * top, reach * mirrored.y) * 0.16f * step(far, radius + 1.0f);
            const float beside = rooms.w - abs(from.x);
            if (along < rooms.z * rooms.y) light *= 0.45f + 0.55f * smoothstep(0.0f, 0.5f, beside);
            light = Crept(light, away, WayTo(at), float2(-from.x, -along), float3(-1.0f, 0.0f, 0.0f), float3(0.0f, 0.0f, -1.0f), float2(0.0f, 1.0f), metre, 1);
        }
        else if (part == kDark)
        {
            light = float3(0.0055f, 0.005f, 0.006f) * (0.15f * lit + GlowAt(at, normal, 0.2f)) + 0.030f * GateAt(at, normal);
            // Under the heap they go on over its sides and its ceiling.
            const float along = AlongTheRooms(at);
            if (at.y < 3.45f && abs(at.x - middle.x) < 2.15f && along > rooms.z * rooms.y - 0.05f)
            {
                const bool above = normal.y < -0.5f;
                const float sideways = normal.x < 0.0f ? -1.0f : 1.0f;
                light = above ? Crept(light, away, along, float2(at.x - middle.x, -along), float3(-1.0f, 0.0f, 0.0f), float3(0.0f, 0.0f, -1.0f), float2(0.0f, 1.0f), metre, 5)
                              : Crept(light, away, along, float2(sideways * at.z, at.y), float3(0.0f, 0.0f, sideways), float3(0.0f, 1.0f, 0.0f), float2(-sideways, 0.0f), metre, sideways > 0.0f ? 2 : 3);
            }
        }
        else if (part == kWall)
        {
            const float along = AlongTheRooms(at);
            const float3 glow = RoomsAt(at, normal) + GateAt(at, normal) * step(rooms.z * rooms.y, along);
            float3 own = float3(0.030f, 0.017f, 0.011f);
            if (seed == 0)
            {
                // Plaster between posts, a rail over the doors' height, a board at the foot.
                const float post = abs(frac(uv.x / 1.8f + 0.5f) - 0.5f) * 1.8f;
                const float rail = min(abs(uv.y - (door.y + 0.06f)), min(uv.y, door.z - uv.y));
                const float grain = 0.86f + 0.28f * (Cloud(uv * 2.1f, 31) - 0.5f) + 0.16f * (Cloud(uv * 37.0f, 32) - 0.5f) * saturate(1.0f - metre * 40.0f);
                const float3 plaster = float3(0.215f, 0.165f, 0.105f) * grain * (0.62f + 0.38f * smoothstep(0.0f, 0.9f, uv.y));
                const float fibre = 0.8f + 0.2f * sin(uv.y * 60.0f + 9.0f * Cloud(uv * float2(30.0f, 1.2f), 33)) * saturate(1.0f - metre * 60.0f);
                const float wood = max(smoothstep(0.055f + metre, 0.055f - metre, post), smoothstep(0.05f + metre, 0.05f - metre, rail));
                own = lerp(plaster, float3(0.052f, 0.029f, 0.017f) * fibre, wood);
                own *= 1.0f - 0.45f * smoothstep(0.03f + metre, 0.0f, min(abs(post - 0.06f), abs(rail - 0.055f)));
            }
            light = own * glow;
            const bool aside = abs(normal.x) > 0.5f;
            const float sideways = aside ? normal.x : -normal.z;
            light = Crept(light, away, along, float2(aside ? sideways * at.z : sideways * (at.x - middle.x), at.y), aside ? float3(0.0f, 0.0f, sideways) : float3(sideways, 0.0f, 0.0f), float3(0.0f, 1.0f, 0.0f),
                          float2(aside ? -sideways : 0.0f, 0.0f), metre, aside ? (sideways > 0.0f ? 2 : 3) : 4);
        }
        else if (part == kCeiling)
        {
            const float along = AlongTheRooms(at);
            if (seed == 1)
            {
                const float2 q = abs(uv);
                const float frame = smoothstep(0.90f, 0.93f, max(q.x, q.y));
                light = lerp(float3(1.0f, 0.66f, 0.34f) * (1.1f * LampOf(int(floor(along / rooms.y))) * (1.0f - 0.35f * dot(uv, uv))) + float3(0.004f, 0.003f, 0.002f), float3(0.004f, 0.0025f, 0.002f), frame);
            }
            else if (seed == 2)
            {
                // A lantern: paper in a thin frame, the flame low in it.
                const int i = int(floor(along / rooms.y));
                const float flaming = float(i) < rooms.z ? LanternOf(i) : mouth.z * (0.95f + 0.05f * sin(seconds * 7.0f + at.x) * sin(seconds * 3.1f));
                const float tall = lantern.w * (float(i) > rooms.z - 1.5f ? lanterns.z : 1.0f);
                const float edge = min(lantern.z - abs(uv.x), min(tall - uv.y, uv.y - 0.06f));
                const float bar = min(abs(uv.x), abs(frac((uv.y - 0.06f) / (tall - 0.06f) * 3.0f + 0.5f) - 0.5f) * (tall - 0.06f) / 3.0f + 0.001f);
                const float wood = max(smoothstep(0.014f + metre, 0.014f - metre, edge), 0.75f * smoothstep(0.004f + metre, 0.004f - metre, bar));
                const float2 flame = float2(uv.x, (uv.y - 0.36f * tall) * 0.5f) / lantern.z;
                light = lerp(float3(1.0f, 0.60f, 0.25f) * (flaming * (0.35f + 1.0f * exp(-1.3f * dot(flame, flame)))), float3(0.012f, 0.006f, 0.004f), wood);
            }
            else
            {
                const float batten = abs(frac(uv.y / 0.45f + 0.5f) - 0.5f) * 0.45f;
                const float board = 0.75f + 0.25f * sin(uv.y * 70.0f + 7.0f * Cloud(uv * float2(0.8f, 9.0f), 41)) * saturate(1.0f - metre * 60.0f);
                const float3 own = lerp(float3(0.10f, 0.060f, 0.034f) * board, float3(0.035f, 0.020f, 0.012f), smoothstep(0.018f + metre, 0.018f - metre, batten));
                light = own * (RoomsAt(at, normal) + float3(1.0f, 0.7f, 0.4f) * (0.10f * LampOf(int(floor(along / rooms.y)))));
                light = Crept(light, away, along, float2(at.x - middle.x, -along), float3(-1.0f, 0.0f, 0.0f), float3(0.0f, 0.0f, -1.0f), float2(0.0f, 1.0f), metre, 5);
            }
        }
        else if (part == kDoor)
        {
            // Paper in a lacquered frame, faded, with a faint pattern, and a round pull where a hand opens it: the middle two beside where they meet,
            // the outer two beside their posts.
            const float2 q = float2(uv.x, uv.y - door.y * 0.5f);
            const float edge = min(door.x * 0.5f - abs(q.x), door.y * 0.5f - abs(q.y));
            const float old = 0.80f + 0.40f * (Cloud(uv * 1.7f + float(seed), 51) - 0.5f) + 0.12f * (Cloud(uv * 23.0f, 52) - 0.5f);
            const float2 wave = float2(frac(uv.x / 0.15f + 0.5f * floor(uv.y / 0.075f)) - 0.5f, frac(uv.y / 0.075f)) * float2(0.15f, 0.075f);
            const float rings = abs(frac(length(wave) / 0.025f) - 0.5f);
            const float printed = smoothstep(0.38f, 0.48f, rings) * saturate(1.0f - metre * 160.0f) * smoothstep(1.25f, 0.5f, uv.y);
            float3 own = float3(0.43f, 0.35f, 0.225f) * old * (1.0f - 0.22f * printed) * (0.75f + 0.25f * smoothstep(0.0f, 0.5f, uv.y));
            const float pull = length(q - float2((seed % 2 == 0 ? -1.0f : 1.0f) * (door.x * 0.5f - 0.085f), -0.12f));
            own = lerp(own, float3(0.05f, 0.036f, 0.018f) * (0.6f + 0.8f * smoothstep(0.018f, 0.030f, pull)), smoothstep(0.034f + metre, 0.034f - metre, pull));
            own = lerp(own, float3(0.012f, 0.008f, 0.007f), smoothstep(0.030f + metre, 0.030f - metre, edge));
            light = own * (RoomsAt(at, normal) + GateAt(at, normal) * step(rooms.z * rooms.y, AlongTheRooms(at)));
            const float sideways = -normal.z;
            light = Crept(light, away, AlongTheRooms(at), float2(sideways * (at.x - middle.x), at.y), float3(sideways, 0.0f, 0.0f), float3(0.0f, 1.0f, 0.0f), float2(0.0f, 0.0f), metre, 4);
        }
        else
        {
            const float3 shown = ShownBy(seed, place, asleep);
            const float tone = 0.6f + 0.6f * Own(seed, 8);
            const int make = int(Own(seed, 9) * 3.99f);
            const float3 plastic = (make == 0 ? float3(0.24f, 0.21f, 0.15f) : make == 1 ? float3(0.13f, 0.13f, 0.14f) : make == 2 ? float3(0.055f, 0.045f, 0.036f) : float3(0.30f, 0.26f, 0.19f)) * tone;
            const float3 around = (GlowAt(at, normal, 0.35f) * 0.45f + 0.016f * lit) * high;
            const bool red = RedOn(seed, place) > 0.0f;
            const float3 shine = lerp(float3(1.0f, 1.0f, 1.0f), kRed, red ? 1.0f - Whitened(seed, place) : 0.0f);
            const float own = shown.x * 0.35f + shown.y * 0.30f + shown.z * 0.08f;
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
                    picture = EyeOn(seed, float2(uv.x * 1.22f, uv.y * 1.22f * aspect + 0.05f), towards, pixel * 1.22f, 1.0f) * float3(1.75f, 1.6f, 1.75f) * shown.x + float3(0.0035f, 0.0035f, 0.005f);
                    // One eye in red: the brightest of the three it is drawn in.
                    if (red) picture = lerp(kRed * (1.5f * max(picture.r, max(picture.g, picture.b))), picture, Whitened(seed, place));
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
