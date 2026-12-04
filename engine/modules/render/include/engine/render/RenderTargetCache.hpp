#pragma once

// Render targets a frame takes by their description and gives back at its end (C declaration 2.3 point 4; Design
// Invariant RD-2; the user's Q4 C, 2026-12-04): Bevy's TextureCache (bevy_render/src/texture/texture_cache.rs:38-61,
// 92-99), from which its directional lights' shadow array is taken each frame at the layers that frame needs
// (bevy_pbr/src/render/light.rs:1525-1538). A target no frame takes any more is let go a few frames later: a camera or a
// light that comes and goes does not make it again each time, and fewer layers or a smaller size than before give the
// memory back. The directional lights' shadow array takes its target here (Shadows.hpp); the point lights' shadows (C2)
// and the environment's maps (C3) take theirs here too.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "engine/kernel/Hash.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::Render {

// How many frames' ends a target stays after the frame that last took it: it is let go at the end of the third frame
// counted from that one (that frame included), as Bevy's frames_since_last_use < 3.
inline constexpr std::uint32_t kCachedTargetFrames = 3;

// render_world's Resource. Its targets are RenderTextures' render targets; no one else lets them go.
class RenderTargetCache final {
public:
    // A target of this description for the rest of this frame: one the cache holds that this frame has not taken yet,
    // else a new one (RenderTextures::CreateTarget, whose rules the description follows).
    TextureId Take(RenderTextures& textures, const RenderTargetDesc& desc);
    // After a frame (render_world's Cleanup, after RenderTextures::EndFrame: the releases go with the next frame's
    // asks): every target counts one more frame since a frame took it, the ones that reach kCachedTargetFrames are let
    // go, and none is taken any more.
    void EndFrame(RenderTextures& textures);
    // The targets it holds.
    [[nodiscard]] std::size_t Count() const noexcept { return entries_.size(); }

private:
    struct Entry {
        TextureId id;
        RenderTargetDesc desc;
        bool taken = false;
        std::uint32_t framesSinceTaken = 0;
    };
    std::vector<Entry> entries_;
};

inline void HashValue(Kernel::Hasher&, const RenderTargetCache&) {}

} // namespace GYO::Engine::Render
