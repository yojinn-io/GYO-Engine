// A TAA camera's prepass, vertex stage (render-pipeline D declaration 3.3 point 8): the Engine's 3D vertex stage
// (Mesh3DVaryingOf) and the vertex's world position the frame before, by the instance's world the frame before
// (vertex buffer slot 2, per instance: render's PassDepth::previousInstances, an Instance3D's world at locations 11 to
// 14) and the vertex's position the frame before (slot 3, per vertex: PassDepth::previousVertices, or the retained
// mesh's own vertices, a Vertex3D's position at location 15). The compiler numbers the inputs in the order they are
// declared: Mesh3DVertex's 0 to 10, then these.
#include "Prepass.hlsli"

MotionVarying main(Mesh3DVertex input, float4 previousWorld0 : TEXCOORD11, float4 previousWorld1 : TEXCOORD12, float4 previousWorld2 : TEXCOORD13,
                   float4 previousWorld3 : TEXCOORD14, float3 previousPosition : TEXCOORD15)
{
    MotionVarying output;
    output.mesh = Mesh3DVaryingOf(input);
    const float4x4 previousWorld = float4x4(previousWorld0, previousWorld1, previousWorld2, previousWorld3);
    output.previousWorldPosition = mul(float4(previousPosition, 1.0f), previousWorld).xyz;
    return output;
}
