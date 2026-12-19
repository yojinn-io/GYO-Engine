// A game's material shader whose vertex stage declares parameters its fragment stage does not: the file keeps one
// layout, the fragment stage's, so the tool refuses it.
#include "Mesh3D.hlsli"

#ifdef GYO_STAGE_VERTEX
cbuffer Move : GYO_MATERIAL_PARAMETERS_REGISTER
{
    float4 offset;
};

Mesh3DVarying VertexMain(Mesh3DVertex input)
{
    input.position += offset.xyz;
    return Mesh3DVaryingOf(input);
}
#endif

float4 main(Mesh3DVarying input) : SV_Target0
{
    return input.color;
}
