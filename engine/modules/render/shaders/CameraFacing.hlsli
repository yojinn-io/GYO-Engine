#ifndef GYO_RENDER_CAMERA_FACING_INCLUDED
#define GYO_RENDER_CAMERA_FACING_INCLUDED
// The effects' vertex stages (ShaderAbi.hpp's particle and trail vertex shaders; render-effects declaration E.4.2 point
// 4, E.5.2 point 3): effect_render's vertices and instances are the same for every camera, and each pass turns them to
// its own camera here. Each hands what it turned to the Engine's (Mesh3D.hlsli's Mesh3DVaryingOf), so any material's
// fragment stage goes with it.
#include "Mesh3D.hlsli"

// The pass's camera axes (worldFromView's rows 0 to 2), each of unit length.
float3 CameraRight() { return normalize(worldFromView[0].xyz); }
float3 CameraUp() { return normalize(worldFromView[1].xyz); }
float3 CameraForward() { return normalize(worldFromView[2].xyz); }

// Below this, the squared length of clipFromWorld's w column's first three lanes: a clip w that does not depend on the
// position (an orthographic camera's; a perspective camera's is the view-space z, its forward axis of unit length).
static const float kOrthographicW = 1e-12f;

// Whether the pass's camera is orthographic: every point sees it along its forward axis.
bool Orthographic()
{
    const float3 w = float3(clipFromWorld[0].w, clipFromWorld[1].w, clipFromWorld[2].w);
    return dot(w, w) < kOrthographicW;
}

// The direction from a world point towards the pass's camera: a perspective camera, to its position; an orthographic
// one, against its forward axis (its line of sight is the same at every point).
float3 ToCamera(float3 at)
{
    return Orthographic() ? -CameraForward() : worldFromView[3].xyz - at;
}

// Below this fraction of |a|^2 |b|^2, a and b are taken as parallel (or one of them as zero): their cross has no
// direction.
static const float kParallel = 1e-12f;

// normalize(cross(a, b)) into across; false (across left as it was) when a and b are parallel or one of them is zero.
bool UnitCross(float3 a, float3 b, inout float3 across)
{
    const float3 c = cross(a, b);
    if (!(dot(c, c) > kParallel * dot(a, a) * dot(b, b))) return false;
    across = normalize(c);
    return true;
}

// The instance's 3x3, given in the camera's axes (x right, y up, z forward), as world columns: Godot's billboard
// (scene/resources/material.cpp:1292-1301, the view's axes times the instance's).
void FaceCamera(inout Mesh3DVertex input)
{
    const float3 right = CameraRight();
    const float3 up = CameraUp();
    const float3 forward = CameraForward();
    const float3 c0 = input.world0.xyz;
    const float3 c1 = input.world1.xyz;
    const float3 c2 = input.world2.xyz;
    input.world0.xyz = right * c0.x + up * c0.y + forward * c0.z;
    input.world1.xyz = right * c1.x + up * c1.y + forward * c1.z;
    input.world2.xyz = right * c2.x + up * c2.y + forward * c2.z;
}

// A trail's band (ShaderAbi.hpp's trail vertex stage; ShaderAbi::TrailVertex): the vertex, a point of the centre line in
// the world (the instance's world is the identity), goes out by its half width (tangent.w) to its side (uv.y 0: -side,
// 1: +side), side = normalize(direction x ToCamera(point)), the camera's right axis when there is none. Its normal faces
// the camera, its tangent is the direction.
void WidenTrail(inout Mesh3DVertex input)
{
    const float3 centre = input.position;
    const float3 direction = input.tangent.xyz;
    const float halfWidth = input.tangent.w;
    const float3 toCamera = ToCamera(centre);
    float3 side = CameraRight();
    float3 normal = -CameraForward();
    if (UnitCross(direction, toCamera, side))
    {
        // The band's plane's normal, on the camera's side.
        normal = cross(side, direction);
    }
    input.position = centre + side * (halfWidth * (input.uv.y * 2.0f - 1.0f));
    input.normal = normal;
    input.tangent = float4(direction, 1.0f);
}
#endif
