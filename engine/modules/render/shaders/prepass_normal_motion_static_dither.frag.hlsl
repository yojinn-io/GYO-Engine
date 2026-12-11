// A TAA camera's prepass's fragment stage: prepass_motion.frag's variant with a normal target, static (a material's own
// vertex stage), dithered (a draw that crossfades) (render's ShaderAbi.hpp).
#define GYO_PREPASS_NORMALS_ON 1
#define GYO_PREPASS_MOTION_STATIC_ON 1
#define GYO_VISIBILITY_RANGE_DITHER_ON 1
#include "prepass_motion.frag.hlsl"
