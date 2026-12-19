// A full-screen shader of the tests (sdl_gpu.shader_data) that breaks its use's ABI: besides its parameters it declares
// the Engine's linear colour uniform, which only a material's linear variant takes (ShaderAbi.hpp). The processor
// writes it (the ABI is not the processor's to judge); render's ShaderLoader refuses it (AbiMismatch).
#include "Fullscreen.hlsli"

cbuffer Constant : register(b0, space3)
{
    float4 colour;
};

#define GYO_LINEAR_COLOUR_REGISTER b1
#include "LinearColour.hlsli"

float4 main(FullscreenVarying input) : SV_Target0
{
    // Reads the linear colour uniform (DXC drops a cbuffer the shader never reads).
    return colour * linearColour.x;
}
