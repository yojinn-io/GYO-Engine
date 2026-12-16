#pragma once

// A 3D camera's temporal anti-aliasing (render-pipeline D declaration section 3; Design Invariant RD-31), as Bevy's
// bevy_anti_alias/src/taa has it (at 6a911653f; line numbers below are of taa/mod.rs unless named): a camera with
// TemporalAntiAliasing (Drawables.hpp) draws its 3D passes with its projection moved by a subpixel jitter, its prepass
// writes the motion of each pixel, and a TAA pass first in its PostProcess phase blends its current picture with its
// history, reprojected by the motion, writing both its picture and its next history.
//
// What stays from frame to frame is the camera's history (CameraHistories, CameraHistory.hpp), which every camera with
// motion keeps; a TAA camera keeps its two TAA histories there besides.

#include <array>
#include <cstdint>
#include <optional>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::Render {

class RenderShaders;
struct ExtractedCamera;
struct CameraPictures;

// The jitter of a camera's frames, in pixels from the pixel's centre (-0.5 to 0.5): Halton(2, 3) less 0.5, 8 of them
// (Bevy's prepare_taa_jitter, bevy_anti_alias/src/taa/mod.rs:368-379), the frame's by the camera's own count (frames
// since its history was reset).
inline constexpr std::array<Math::Vec2, 8> kTaaJitter{{
    {0.0F, 0.0F},
    {0.0F, -0.16666666F},
    {-0.25F, 0.16666669F},
    {0.25F, -0.3888889F},
    {-0.375F, -0.055555552F},
    {0.125F, 0.2777778F},
    {-0.125F, -0.2777778F},
    {0.375F, 0.055555582F},
}};
[[nodiscard]] constexpr Math::Vec2 TaaJitterOf(const std::uint64_t frame) noexcept { return kTaaJitter[frame % kTaaJitter.size()]; }

// clipFromView moved by a jitter of offset pixels over a view of viewSize pixels (Bevy's TemporalJitter::jitter_projection,
// bevy_render/src/camera.rs:889-903): clip x, y less (2, -2) * offset / viewSize times clip w, so every point moves by
// offset pixels the other way on the screen, an orthographic projection (translated) and a perspective one (sheared by
// its z column) alike. Bevy writes the two cases for its right-handed projections; the one formula gives its values for
// them and the same move for GYO's left-handed ones (math's MakePerspective: w is +z).
[[nodiscard]] Math::Matrix4 JitterProjection(Math::Matrix4 clipFromView, Math::Vec2 offset, Math::Vec2 viewSize) noexcept;

// What a TAA camera draws with this frame (ExtractedCamera::taa).
struct CameraTaa final {
    // The history it reads (written the frame before) and the one it writes; read is not read when reset is true.
    TextureId read{};
    TextureId write{};
    // Its TAA starts again this frame: its camera's history does (CameraHistory::reset, CameraHistory.hpp), or the
    // TAA history it would read has no picture (made anew at a new size, output or format, or a frame not drawn).
    bool reset = true;
    // The jitter of this frame (kTaaJitter), and its world to clip space with it, which its 3D passes draw with.
    Math::Vec2 jitter{};
    Math::Matrix4 jitteredClipFromWorld{};
};

// A TAA camera's TAA pass (Bevy's temporal_anti_alias node, in its EarlyPostProcess): it takes a write of the camera's
// pictures (TakePostProcessWrite, Compose.hpp), reads the source, its history (not on a reset), its motion and its
// depth, and writes the whole destination and its next history (PassFullscreen::moreTargets). nullopt: the camera has
// no TAA this frame, or no picture, or no prepass with motion. shaders: the render World's (kTaa*, ShaderAbi.hpp).
[[nodiscard]] std::optional<PassFullscreen> CameraTaaPass(RenderShaders& shaders, ExtractedCamera& camera, CameraPictures& pictures,
                                                          RenderTextures& textures);

} // namespace GYO::Engine::Render
