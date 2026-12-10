// The sky on a target of bytes (a camera without Hdr): graded and tonemapped with the camera's grading and curve and
// sRGB-encoded in this shader, as standard.frag does (Bevy runs its tonemapping pass after the sky instead); opaque.
#include "Skybox.hlsli"
#include "Tonemapping.hlsli"

float4 main(FullscreenVarying input) : SV_Target0
{
    const float3 light = SkyboxLight(input);
    return float4(LinearToSrgb(ToneMapping((uint)brightnessTonemapping.y, light, grading)), 1.0f);
}
