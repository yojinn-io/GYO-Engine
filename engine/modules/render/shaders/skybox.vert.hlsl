// Ported from Bevy (bevy_core_pipeline/src/skybox/skybox.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
// The sky, vertex stage (C declaration 4.3 point 3; Design Invariant RD-30; ShaderAbi.hpp's kSkybox*): one triangle over
// the pass's viewport, as fullscreen.vert's, at the far plane (clip z = w = 1), so the LESS_OR_EQUAL depth test keeps it
// only where the depth is still the far plane (Bevy's skybox_vertex, bevy_core_pipeline/src/skybox/skybox.wesl:64-73,
// at its reverse-Z far plane 0).
#include "Fullscreen.hlsli"

FullscreenVarying main(uint vertex : SV_VertexID)
{
    const float2 uv = float2(float(vertex >> 1), float(vertex & 1u)) * 2.0f;
    FullscreenVarying output;
    output.position = float4(uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 1.0f, 1.0f);
    output.uv = uv;
    return output;
}
