// A trail's band (render-effects declaration E.5.2 point 3; ShaderAbi.hpp's trail vertex stage): each vertex turned
// out to its side for the pass's camera (CameraFacing.hlsli's WidenTrail), then the Engine's.
#include "CameraFacing.hlsli"

Mesh3DVarying main(Mesh3DVertex input)
{
    WidenTrail(input);
    return Mesh3DVaryingOf(input);
}
