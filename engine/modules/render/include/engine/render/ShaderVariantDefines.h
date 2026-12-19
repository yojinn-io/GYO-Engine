#ifndef GYO_RENDER_SHADER_VARIANT_DEFINES_H
#define GYO_RENDER_SHADER_VARIANT_DEFINES_H
/* The defines a game shader's variant is compiled with (E declaration E.3.3 point 4; Design Invariant RD-4): the one
   table render's ShaderAbi.hpp and sdl_gpu's shader tool expand (a host program that cannot include render's C++).
   Each entry is X(key field, value, define, defined value): a variant whose ShaderVariantKey has that field at that
   value (the shader file's value, ShaderData.hpp) is compiled with the define. A new value of an axis adds its row here
   (C4's prepass, F2's dither). Plain #defines and a C comment, as ViewTextures.h. */
#define GYO_SHADER_VARIANT_DEFINE_LIST(X)          \
    X(stage, 1, GYO_STAGE_VERTEX, 1)               \
    X(pass, 2, GYO_PASS_PREPASS, 1)                \
    X(colourSpace, 2, GYO_TARGET_LINEAR, 1)        \
    X(dither, 1, GYO_VISIBILITY_RANGE_DITHER_ON, 1)
#endif
