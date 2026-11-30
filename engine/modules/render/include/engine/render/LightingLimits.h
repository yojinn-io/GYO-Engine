#ifndef GYO_RENDER_LIGHTING_LIMITS_H
#define GYO_RENDER_LIGHTING_LIMITS_H
/* The lights one view holds at most (render-pipeline declaration 19.3 point 3; ShaderAbi.hpp's kMaxDirectionalLights,
   kMaxPointLights; shaders/Lighting.hlsli). Plain #defines and a C comment: both C++'s and HLSL's preprocessors read
   this file (as TonemappingMethods.h). */
#define GYO_MAX_DIRECTIONAL_LIGHTS 10
#define GYO_MAX_POINT_LIGHTS 256
#endif
