// A trail's band (render-effects declaration E.5.2 point 3; ShaderAbi.hpp's trail vertex shader): each vertex is a point
// of the centre line, in the world (the instance's world is the identity); tangent xyz is the line's direction there
// and w its half width; uv.y 0 or 1 says which side. The side is across the direction and the line to the camera:
// normalize(direction x (camera position - point)); along the line of sight there is none, and the camera's right axis
// is the side. The vertex goes out by its half width to its side; its normal faces the camera, its tangent is the
// direction.
#include "CameraFacing.hlsli"

Mesh3DVarying main(Mesh3DVertex input)
{
    const float3 centre = input.position;
    const float3 direction = input.tangent.xyz;
    const float halfWidth = input.tangent.w;
    const float3 toCamera = worldFromView[3].xyz - centre;
    const float3 across = cross(direction, toCamera);
    const bool seen = dot(across, across) > 1e-12f * dot(direction, direction) * dot(toCamera, toCamera);
    const float3 side = seen ? normalize(across) : CameraRight();
    // The band's plane's normal, on the camera's side (cross(side, direction) is when side came from the camera).
    float3 normal = cross(side, direction);
    if (dot(normal, toCamera) < 0.0f) normal = -normal;
    if (!(dot(normal, normal) > 0.0f)) normal = -CameraForward();
    input.position = centre + side * (halfWidth * (input.uv.y * 2.0f - 1.0f));
    input.normal = normal;
    input.tangent = float4(direction, 1.0f);
    return Mesh3DVaryingOf(input);
}
