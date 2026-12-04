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
#endif
