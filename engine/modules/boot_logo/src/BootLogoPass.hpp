#pragma once

// The pass boot_logo draws: pure functions, no World.

#include <cstdint>
#include <optional>

#include "engine/math/geometry/Rect.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::BootLogo::Detail {

// Where the picture goes on a target of targetWidth by targetHeight pixels: centred, its height heightShare of the
// shorter side, its width in the picture's proportions, the whole made smaller when wider than the target. nullopt
// when the target or the picture has no size.
[[nodiscard]] std::optional<Math::Rect> PictureRect(std::uint32_t targetWidth, std::uint32_t targetHeight, std::uint32_t pictureWidth,
                                                    std::uint32_t pictureHeight, float heightShare);

struct TargetPixels final {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend bool operator==(const TargetPixels&, const TargetPixels&) = default;
};
// The picture's texture and where it goes.
struct PicturePlace final {
    Render::TextureId texture;
    Math::Rect rect;
};

// The pass at this opacity (1: opaque, towards 0 while fading) on target 0: the background over the whole target, then
// the picture (nullopt: none). With no target size (target nullopt) the view is the unit square stretched over the
// target and the pass is the background alone (PictureRect gives no place without a size).
[[nodiscard]] Render::Pass2D LogoPass(Render::Color8 background, float opacity, std::optional<TargetPixels> target,
                                      std::optional<PicturePlace> picture);

} // namespace GYO::Engine::BootLogo::Detail
