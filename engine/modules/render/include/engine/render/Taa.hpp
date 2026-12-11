#pragma once

// A 3D camera's temporal anti-aliasing (render-pipeline D declaration section 3; Design Invariant RD-31), as Bevy's
// bevy_anti_alias/src/taa has it (at 6a911653f; line numbers below are of taa/mod.rs unless named): a camera with
// TemporalAntiAliasing (Drawables.hpp) draws its 3D passes with its projection moved by a subpixel jitter, its prepass
// writes the motion of each pixel, and a TAA pass first in its PostProcess phase blends its current picture with its
// history, reprojected by the motion, writing both its picture and its next history.
//
// What stays from frame to frame is the render World's (TaaHistories), keyed by the source's target table and the
// camera entity, as HdrTargets and TargetTextures are (render.zh-Hant.md section 7.3): the camera itself is extracted
// anew every frame. Bevy keeps the histories as components of the camera's render entity, its jitter by the global
// FrameCount; here each camera counts its own frames, from 0 at every reset.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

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

// A 3D camera drawing with TemporalAntiAliasing this frame (camera_render's extract), and what its histories need.
struct TaaNeed final {
    std::uint64_t camera = 0;
    // The pass target its own target maps to (nullopt: the main target): its histories follow its size.
    std::optional<TextureId> output;
    // Its pictures are linear light (Rgba16Float), else bytes: its histories are of their format.
    bool hdr = false;
    // Its TemporalAntiAliasing::reset.
    bool reset = false;
    // Its view this frame: world to clip space unjittered (CameraView::clipFromWorld), its projection
    // (ComputedCamera::clipFromView), world to view space, and its viewport's size in pixels (the jitter's unit).
    Math::Matrix4 clipFromWorld{};
    Math::Matrix4 clipFromView{};
    Math::Matrix4 viewFromWorld{};
    Math::Vec2 viewSize{};
};

// What a TAA camera draws with this frame (ExtractedCamera::taa).
struct CameraTaa final {
    // The history it reads (written the frame before) and the one it writes; read is not read when reset is true.
    TextureId read{};
    TextureId write{};
    // The history starts again this frame: the camera's reset, a history made this frame, or one whose last picture the
    // GPU did not get (made again at a new size, or a frame not drawn: RenderTextures::HasPicture).
    bool reset = true;
    // The jitter of this frame (kTaaJitter), and its world to clip space with it, which its 3D passes draw with.
    Math::Vec2 jitter{};
    Math::Matrix4 jitteredClipFromWorld{};
    // Its unjittered world to clip space the frame before (this frame's on a reset), which its motion is measured from
    // (Bevy's PreviousViewData::unjittered_clip_from_world, bevy_pbr/src/prepass/mod.rs:197-218).
    Math::Matrix4 previousClipFromWorld{};
};

// camera_render's Resource in the render World: each TAA camera's two histories (render targets of its pictures' format,
// following its target's size, read between their texels linearly), the frames it drew since its last reset, and its
// world to clip space of the frame before.
struct TaaHistories final {
    static constexpr bool kInSummary = false;
    struct Entry {
        std::uint64_t camera = 0;
        std::optional<TextureId> output;
        bool hdr = false;
        std::array<TextureId, 2> histories{};
        std::uint64_t frames = 0;
        Math::Matrix4 previousClipFromWorld{};
    };
    // The source's target table they were made for (RenderTargets::Table, TargetTextures::table); 0 before the first.
    std::uint64_t table = 0;
    std::vector<Entry> entries;

    [[nodiscard]] const Entry* Of(std::uint64_t camera) const noexcept;
};

// Brings histories in step with this frame's needs (table: the source's target table) and gives each need what its camera
// draws with, in needs' order: another table than the last lets go of every history (a replaced source World's ids are
// other cameras); a camera not in needs, or drawing with another output or format, has its histories let go (made anew
// when it draws again: reset). Each kept camera's histories swap by its count's parity (Bevy's by FrameCount's,
// :392-430), its count goes up by one and its world to clip space is kept for the next frame.
[[nodiscard]] std::vector<CameraTaa> SyncTaaHistories(std::span<const TaaNeed> needs, std::uint64_t table, RenderTextures& textures,
                                                      TaaHistories& histories);

// A TAA camera's TAA pass (Bevy's temporal_anti_alias node, in its EarlyPostProcess): it takes a write of the camera's
// pictures (TakePostProcessWrite, Compose.hpp), reads the source, its history (not on a reset), its motion and its
// depth, and writes the whole destination and its next history (PassFullscreen::moreTargets). nullopt: the camera has
// no TAA this frame, or no picture, or no prepass with motion. shaders: the render World's (kTaa*, ShaderAbi.hpp).
[[nodiscard]] std::optional<PassFullscreen> CameraTaaPass(RenderShaders& shaders, ExtractedCamera& camera, CameraPictures& pictures,
                                                          RenderTextures& textures);

} // namespace GYO::Engine::Render
