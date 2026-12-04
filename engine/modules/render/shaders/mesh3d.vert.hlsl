// The 3D pass, vertex stage: the Engine's (Mesh3D.hlsli's Mesh3DVaryingOf), for a material without one of its own.
#include "Mesh3D.hlsli"

Mesh3DVarying main(Mesh3DVertex input)
{
    return Mesh3DVaryingOf(input);
}
