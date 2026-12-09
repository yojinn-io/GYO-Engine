// The depth-only pass, vertex stage: the 3D pass's vertex stage without uv and colour. It takes the 3D pass's whole
// vertex input (Mesh3DVertex: the shader compiler numbers the inputs in the order they are declared, so a struct that
// left uv out would move the world to uv's location) and the pass's clip from world at the 3D pass's uniform slot. Its
// position is mesh3d.vert's, by the same precise formula (Mesh3DWorldPosition, Mesh3DClipPosition): a depth prepass
// draws the depth the 3D pass draws.
#include "Mesh3D.hlsli"

float4 main(Mesh3DVertex input) : SV_Position
{
    return Mesh3DClipPosition(Mesh3DWorldPosition(input));
}
