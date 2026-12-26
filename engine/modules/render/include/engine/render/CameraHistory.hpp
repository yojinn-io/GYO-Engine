#pragma once

// What a 3D camera with motion keeps from frame to frame (render-pipeline G declaration 2.3 point 2, widening D
// declaration 3.3 point 3): a camera with TemporalAntiAliasing, MotionBlur or MotionVectorPrepass (and Msaa Off) has its
// prepass write each pixel's motion, measured from its view of the frame before; a TAA camera keeps its two histories
// besides. Bevy keeps these as components of the camera's render entity (PreviousViewData,
// bevy_pbr/src/prepass/mod.rs:197-218; the TAA histories, bevy_anti_alias/src/taa/mod.rs:392-430); here the camera is
// extracted anew every frame, so they are the render World's (CameraHistories), keyed by the source's target table and
// the camera entity, as HdrTargets and TargetTextures are (render.zh-Hant.md section 7.3). Each camera counts its own
// frames, from 0 at every reset (Bevy the global FrameCount): its TAA jitter and its motion blur's noise follow it.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/Taa.hpp"

namespace GYO::Engine::Render {

// A 3D camera with motion this frame (camera_render's extract), and what its history needs.
struct CameraHistoryNeed final {
    std::uint64_t camera = 0;
    // The pass target its own target maps to (nullopt: the main target): its TAA histories follow its size.
    std::optional<TextureId> output;
    // Its pictures are linear light (Rgba16Float), else bytes: its TAA histories are of their format.
    bool hdr = false;
    // It draws TemporalAntiAliasing: it keeps two TAA histories besides its view.
    bool taa = false;
    // Its CameraCut::reset.
    bool cut = false;
    // Its view this frame: world to clip space unjittered (CameraView::clipFromWorld), its projection
    // (ComputedCamera::clipFromView), world to view space, and its viewport's size in pixels (the jitter's unit).
    Math::Matrix4 clipFromWorld{};
    Math::Matrix4 clipFromView{};
    Math::Matrix4 viewFromWorld{};
    Math::Vec2 viewSize{};
};

// What a camera with motion draws with this frame (ExtractedCamera::history).
struct CameraHistory final {
    // Its history starts again this frame: its CameraCut, or a history made this frame (a new camera, one back). Its
    // motion is then measured from this frame's view (none), and neither its TAA nor its motion blur blends the frames
    // before. Its TAA alone starts again besides when its TAA history has no picture (CameraTaa::reset): its view goes on.
    bool reset = true;
    // Its frames since the last reset of its history or of its TAA (0 then): its TAA jitter's (kTaaJitter) and its motion
    // blur's noise.
    std::uint64_t frame = 0;
    // Its unjittered world to clip space the frame before (this frame's on a reset), which its motion is measured from
    // (Bevy's PreviousViewData::unjittered_clip_from_world).
    Math::Matrix4 previousClipFromWorld{};
};

// A camera's history this frame, and its TAA's when it draws TemporalAntiAliasing.
struct SyncedCameraHistory final {
    CameraHistory history;
    std::optional<CameraTaa> taa;
};

// camera_render's Resource in the render World: each camera with motion's frames since its last reset and its world to
// clip space of the frame before, and a TAA camera's two histories (render targets of its pictures' format, following
// its target's size, read between their texels linearly).
struct CameraHistories final {
    static constexpr bool kInSummary = false;
    struct Entry {
        std::uint64_t camera = 0;
        std::optional<TextureId> output;
        bool hdr = false;
        std::optional<std::array<TextureId, 2>> taa;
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
// other cameras); a camera not in needs has its history let go (made anew when it draws again: reset); a camera no
// longer drawing TAA, or drawing with another output or format, has its TAA histories let go, one starting to draw TAA
// (or at the new output or format) has them made (its TAA reset, its view going on). Each kept TAA camera's histories swap by its count's parity (Bevy's by FrameCount's), each count goes up by
// one and each world to clip space is kept for the next frame.
[[nodiscard]] std::vector<SyncedCameraHistory> SyncCameraHistories(std::span<const CameraHistoryNeed> needs, std::uint64_t table,
                                                                   RenderTextures& textures, CameraHistories& histories);

} // namespace GYO::Engine::Render
