#ifndef GYO_RENDER_VIEW_TEXTURES_INCLUDED
#define GYO_RENDER_VIEW_TEXTURES_INCLUDED
// The view's textures a material's shader may read after its own (C declaration 1.2 point 1; the C++ side is
// include/engine/render/ShaderAbi.hpp's kViewTextures, Design Invariant RD-4): ViewTextures.h's list, each declared
// under its name with its sampler (name + "Sampler"):
//   viewShadows              slot 0, the directional (and, C2, spot) lights' shadows, compared LESS_OR_EQUAL (1 where
//                            the reference is no farther than the stored depth)
//   viewPointShadows         slot 1, the point lights' shadows (C2), compared as slot 0
//   viewEnvironmentDiffuse   slot 2, the environment's diffuse light (C3)
//   viewEnvironmentSpecular  slot 3, the environment's specular light (C3)
//   viewAmbientOcclusion     slot 4, the ambient occlusion (C4), one value per pixel of the view's target
//   viewPrepassDepth         slot 5, the camera's prepass depth (E3's forward decals), one value per pixel of the view's
//                            target; no fallback (a draw whose shader reads it on a pass without one is not drawn)
// A shader reads the ones it needs. The shader tool gives their registers (GYO_VIEW_TEXTURE_<slot> and
// GYO_VIEW_SAMPLER_<slot>): it reads the shader once, then compiles it with the slots it reads right after its own
// textures, in slot order with no gap, and the lights' buffers (Lighting.hlsli) right after them; it records those
// slots, and the backend binds the view's texture, or its fallback where the view has none (an array of one layer and
// a cube array cleared to far, black cubes, a white texture).
#include "../include/engine/render/ViewTextures.h"

#ifndef GYO_VIEW_TEXTURE_0
#error "the shader tool gives the view's textures' registers (GYO_VIEW_TEXTURE_<slot>, GYO_VIEW_SAMPLER_<slot>)"
#endif

#define GYO_VIEW_TEXTURE_DECLARED(slot, name, textureType, samplerType) \
    textureType name : register(GYO_VIEW_TEXTURE_##slot, space2);       \
    samplerType name##Sampler : register(GYO_VIEW_SAMPLER_##slot, space2);
GYO_VIEW_TEXTURE_LIST(GYO_VIEW_TEXTURE_DECLARED)
#undef GYO_VIEW_TEXTURE_DECLARED
#endif
