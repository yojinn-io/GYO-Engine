#ifndef GYO_RENDER_VIEW_TEXTURES_H
#define GYO_RENDER_VIEW_TEXTURES_H
/* The view's textures a material's shader may read after its own (C declaration 1.2 point 1; Design Invariant RD-4):
   the one list the three sides that name them expand, render's ShaderAbi.hpp (the slots and their names), the shaders'
   ViewTextures.hlsli (their declarations) and sdl_gpu's shader tool (the slots a compiled shader reads, found by name).
   Each entry is X(slot, name, HLSL texture type, HLSL sampler type), in slot order from 0; slot s is bit s of the view
   textures a shader reads. Plain #defines and a C comment: both C++'s and HLSL's preprocessors read this file (as
   LightingLimits.h). */
#define GYO_VIEW_TEXTURE_LIST(X)                                          \
    X(0, viewShadows, Texture2DArray<float>, SamplerComparisonState)      \
    X(1, viewPointShadows, TextureCubeArray<float>, SamplerComparisonState) \
    X(2, viewEnvironmentDiffuse, TextureCube<float4>, SamplerState)       \
    X(3, viewEnvironmentSpecular, TextureCube<float4>, SamplerState)      \
    X(4, viewAmbientOcclusion, Texture2D<float>, SamplerState)        \
    X(5, viewPrepassDepth, Texture2D<float>, SamplerState)
#endif
