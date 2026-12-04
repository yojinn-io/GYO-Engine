// A particle facing the camera (ParticleFacing::Camera): the instance's 3x3 (its angle's turn round z times its size)
// in the pass's camera axes, its fourth column its position.
#include "ParticleFacing.hlsli"

Mesh3DVarying main(Mesh3DVertex input)
{
    FaceCamera(input);
    return Mesh3DVaryingOf(input);
}
