// A particle along its velocity (ParticleFacing::Velocity; Godot's PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY with a billboard):
// the instance's second column is its y axis (along the velocity, its length), the first column's length its width;
// its x axis is turned round y to the camera (x = the direction to the camera crossed with y, the axes the Camera
// facing has), z is x crossed with y. A velocity of zero or along the line of sight leaves no such x: the quad faces the
// camera at its width instead.
#include "ParticleFacing.hlsli"

Mesh3DVarying main(Mesh3DVertex input)
{
    const float width = length(input.world0.xyz);
    const float3 y = input.world1.xyz;
    const float3 toCamera = worldFromView[3].xyz - input.world3.xyz;
    const float3 across = cross(toCamera, y);
    if (dot(across, across) > 1e-12f * dot(toCamera, toCamera) * dot(y, y) && dot(y, y) > 0.0f)
    {
        const float3 x = normalize(across);
        input.world0.xyz = x * width;
        input.world2.xyz = normalize(cross(x, y)) * width;
    }
    else
    {
        input.world0 = float4(width, 0.0f, 0.0f, 0.0f);
        input.world1 = float4(0.0f, width, 0.0f, 0.0f);
        input.world2 = float4(0.0f, 0.0f, width, 0.0f);
        FaceCamera(input);
    }
    return Mesh3DVaryingOf(input);
}
