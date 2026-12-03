#ifndef GYO_RENDER_LIGHTING_LIMITS_H
#define GYO_RENDER_LIGHTING_LIMITS_H
/* The lights one view holds at most (render-pipeline declaration 19.3 point 3; ShaderAbi.hpp's kMaxDirectionalLights,
   kMaxPointLights; shaders/Lighting.hlsli), and the shadows' values both sides take (C declaration 2.3 points 6 and 7:
   the cascades of one light, the shadow filtering methods, the instance flag of a mesh that receives no shadow, the
   view's textures). Plain #defines and a C comment: both C++'s and HLSL's preprocessors read this file (as
   TonemappingMethods.h). */
#define GYO_MAX_DIRECTIONAL_LIGHTS 10
#define GYO_MAX_POINT_LIGHTS 256
/* Bevy's MAX_CASCADES_PER_LIGHT (bevy_pbr/src/render/light.rs:236-244). */
#define GYO_MAX_CASCADES_PER_LIGHT 4
/* ShadowFilteringMethod's values (Lights.hpp; Bevy's bevy_light/src/lib.rs:291-318, Temporal not yet: RC-C1-1). */
#define GYO_SHADOW_FILTER_HARDWARE_2X2 1
#define GYO_SHADOW_FILTER_GAUSSIAN 2
/* GpuDirectionalLight::shadow.x of a light with no shadow (ShaderAbi.hpp, Lighting.hlsli). */
#define GYO_NO_SHADOW_LAYER (-1)
/* Instance3D::flags (RenderCommands.hpp): bit 0, the mesh receives no shadow (NotShadowReceiver). */
#define GYO_INSTANCE_NOT_SHADOW_RECEIVER 1u
/* The view's textures a lit material samples after its own (ShaderAbi.hpp's kViewTextures): the directional and spot
   lights' shadows, the point lights' shadows, the environment's diffuse and specular light, the ambient occlusion. */
#define GYO_VIEW_TEXTURES 5
#endif
