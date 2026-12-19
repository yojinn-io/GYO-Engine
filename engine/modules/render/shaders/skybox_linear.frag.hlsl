// The sky on a target of linear light (a camera with Hdr): its light as it is, for the camera's tonemapping pass;
// opaque.
#include "Skybox.hlsli"

float4 main(FullscreenVarying input) : SV_Target0
{
    return float4(SkyboxLight(input), 1.0f);
}
