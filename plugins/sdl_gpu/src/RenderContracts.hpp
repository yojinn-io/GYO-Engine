#pragma once

// What sdl_gpu asserts of a frame before it draws it (render-pipeline declaration 4.3 and 14.11: "契約（寫明、後端斷言）"):
// render's contracts the frame's data alone tells. In GYO's words: no SDL type (SDL-1).

#include "engine/base/Assert.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Plugins::SDLGPU {

// RP-3: "讀的 target 必須這一幀寫過或明示沿用，兩者皆非就斷言" (FirstUnwrittenRead); a 3D pass's depth target the size
// of its colour target on the data side (FirstDepthOfAnotherSize); a multisampled target only drawn on and resolved
// (FirstMultisampledRead, FirstMismatchedResolve) and a 3D pass's depth of its colour target's samples
// (FirstDepthOfOtherSamples). Each is a Programmer Error.
inline void RequireRenderContracts(const Engine::Render::RenderCommands& commands, const Engine::Render::RenderTextures& textures) {
    GYO_ASSERT(!Engine::Render::FirstUnwrittenRead(commands, textures) &&
               "a pass samples a render target neither drawn on this frame nor retained with a picture (RP-3)");
    GYO_ASSERT(!Engine::Render::FirstDepthOfAnotherSize(commands, textures) && "a 3D pass's depth target is not the size of its target");
    GYO_ASSERT(!Engine::Render::FirstMultisampledRead(commands, textures) && "a pass samples a multisampled render target");
    GYO_ASSERT(!Engine::Render::FirstMismatchedResolve(commands, textures) &&
               "a resolve from a target not multisampled, to a multisampled one, or between two of other formats or sizes");
    GYO_ASSERT(!Engine::Render::FirstDepthOfOtherSamples(commands, textures) && "a 3D pass's depth target has other samples than its target");
}

} // namespace GYO::Plugins::SDLGPU
