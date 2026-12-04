#pragma once

// Composing a frame from its views (docs/architecture/target/v2/render.zh-Hant.md, section 8.2; SDL declaration section
// 6.4 "合成"; render-pipeline declaration section 14, phases): each pipeline puts the passes of a camera in a phase of
// that camera's slot of CameraPasses (sprite_render's 2D in Transparent, mesh_render's 3D in Opaque, ui_render's UI in
// Overlay), and the passes of views that are no camera's (a point or spot light's shadow map) in beforeCameras;
// camera_render then writes them to RenderCommands: those first, then camera by camera in the cameras' order, each
// camera's clear first, then its phases in order. So a HUD's 2D camera (order 1) comes after the world's 3D camera
// (order 0), and a camera's post-processing after its scene, whichever pipeline ran first.
//
// Bevy runs each camera's schedule (CameraRenderGraph) with its system sets Prepass, MainPass, EarlyPostProcess,
// PostProcess chained (bevy_core_pipeline/src/schedule.rs:50,69) and the views that are no camera's
// (RootNonCameraView: the point and spot lights' shadows, bevy_pbr/src/render/light.rs:2235,2328; a directional light's
// cascades follow the camera) before the cameras (camera_driver, :136-152); the cameras by order (sort_cameras,
// bevy_render/src/camera.rs:836). Here a pass is data a backend records later (RD-1), so a phase is a list of passes,
// not a system set: a pipeline adds a pass to a phase with a System, and the order inside a phase is the order of
// those Systems (before / after).
#include <array>
#include <optional>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "engine/kernel/Hash.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderShaders.hpp"

namespace GYO::Engine::Render {

// The phases of a camera, in the order they are drawn (Bevy's Core3dSystems and Core2dSystems with the main pass in two
// and the UI's place after post-processing, bevy_ui_render/src/lib.rs:302). The values are the order and the index of
// a camera's list (from 0, unlike GYO's other enums, so every value, CameraPhase{} too, is a phase).
enum class CameraPhase : std::uint8_t {
    // Before the main pass: depth-only passes that later passes test against or sample (Bevy's Prepass).
    Prepass = 0,
    // The opaque scene (Bevy's main_opaque_pass_3d): mesh_render's Pass3D, whose blended draws follow its opaque ones.
    Opaque,
    // What is blended over the scene (Bevy's main_transparent_pass_3d and Transparent2d): sprite_render's Pass2D.
    Transparent,
    // Full-screen passes over the camera's picture, before its output pass (Bevy's EarlyPostProcess and PostProcess:
    // bloom; the tonemapping and FXAA are the output pass, ComposePasses).
    PostProcess,
    // Over everything of the camera, after post-processing (Bevy's ui_pass): ui_render's Pass2D.
    Overlay,
};
inline constexpr std::size_t kCameraPhaseCount = static_cast<std::size_t>(CameraPhase::Overlay) + 1;

// What a camera with a picture (ExtractedCamera::picture) draws a phase on: its multisampled picture (its picture when
// it has no Msaa) for the scene, its picture for PostProcess, its target for the rest. The one place that says so:
// PhaseTarget gives the pipelines their pass targets from it, and ComposePasses puts the resolve and the output pass
// where it changes.
enum class PhaseSurface : std::uint8_t { Multisampled, Picture, Target };
[[nodiscard]] constexpr PhaseSurface SurfaceOf(const CameraPhase phase) noexcept {
    switch (phase) {
    case CameraPhase::Prepass:
    case CameraPhase::Opaque:
    case CameraPhase::Transparent: return PhaseSurface::Multisampled;
    case CameraPhase::PostProcess: return PhaseSurface::Picture;
    case CameraPhase::Overlay: return PhaseSurface::Target;
    }
    return PhaseSurface::Target;
}

// One camera's passes, phase by phase.
class CameraPhases final {
public:
    [[nodiscard]] std::vector<RenderPass>& operator[](const CameraPhase phase) noexcept { return lists_[static_cast<std::size_t>(phase)]; }
    [[nodiscard]] const std::vector<RenderPass>& operator[](const CameraPhase phase) const noexcept {
        return lists_[static_cast<std::size_t>(phase)];
    }
    // The lists in the order they are drawn.
    [[nodiscard]] std::span<std::vector<RenderPass>> InOrder() noexcept { return lists_; }
    // The lists of the phases up to last (included), and of those after it, in the order they are drawn.
    [[nodiscard]] std::span<std::vector<RenderPass>> Through(const CameraPhase last) noexcept {
        return InOrder().first(static_cast<std::size_t>(last) + 1);
    }
    [[nodiscard]] std::span<std::vector<RenderPass>> After(const CameraPhase last) noexcept {
        return InOrder().subspan(static_cast<std::size_t>(last) + 1);
    }

private:
    std::array<std::vector<RenderPass>, kCameraPhaseCount> lists_;
};

// render's Resource in the render World (camera_render): one slot per extracted camera (ExtractedCameras' order, made
// when the cameras are extracted) and the passes of views that are no camera's; ComposePasses empties them.
struct CameraPasses final {
    // Passes before every camera: the views that are no camera's (Bevy's RootNonCameraView: a point or spot light's
    // shadow map).
    std::vector<RenderPass> beforeCameras;
    std::vector<CameraPhases> byCamera;
};

inline void HashValue(Kernel::Hasher&, const CameraPasses&) {}

// Appends the frame's passes to out (and the cameras' retained targets to out.retained): beforeCameras, then camera by
// camera in order. A camera's clear goes first (as
// Bevy: a window is cleared once a frame, each camera's picture put within its viewport): the first camera on a
// target (no camera before it is on that target and no pass in out draws colour on it) clears the whole target with
// its colour (a Pass2D with clear only: the letterbox bars); a later camera with a colour clears its own viewport (a
// Pass2D whose one draw is an opaque rectangle over it); a camera without one clears nothing. Then the camera's phases
// in CameraPhase's order, each phase's passes in their order. Empties every list.
//
// A camera with a picture (ExtractedCamera::picture: Hdr, Msaa or Fxaa; render-pipeline declaration section 16, revision
// 16.8, and D declaration 2.3 point 2) clears its target as one without does, its picture being its own: its picture is
// cleared whole each frame (its multisampled picture when it has Msaa; to its colour, or transparent black: it draws over
// what the cameras before it drew, which its picture does not hold); its phases draw on what SurfaceOf says, a
// PassResolve averaging the multisampled picture into its picture where the scene ends, its bloom passes (BloomPasses,
// Bloom.hpp; a camera with Bloom) first in its PostProcess phase; then, where its phases reach
// its target, its output pass puts the picture on its target over its viewport (its tonemapping with Hdr, then its FXAA
// pass with Fxaa; the copy pass with neither), replacing what is there when it is the first camera on the target and blending over it
// (alpha) when it is not (Bevy's upscaling, bevy_core_pipeline/src/upscaling/mod.rs:70-78); then its Overlay, bytes on
// its target (RP-4). So such a camera keeps what earlier cameras drew where it draws nothing, as one without does.
// shaders: the render World's (RenderShaders.hpp), which names the output passes' shaders.
void ComposePasses(const ExtractedCameras& cameras, CameraPasses& passes, RenderShaders& shaders, RenderCommands& out);

// Where a camera's passes of a phase draw: for a camera with a picture, the texture of SurfaceOf(phase); for one
// without, its target. The pipelines take their pass targets from here.
[[nodiscard]] std::optional<TextureId> PhaseTarget(const ExtractedCamera& camera, CameraPhase phase) noexcept;

// A Hdr camera's tonemapping pass: the built-in full-screen shader (ShaderAbi.hpp, kTonemappingFragmentSource; its id
// from shaders) over viewport of output, sampling picture, the method and the grading in its parameters, put on output
// by blend.
[[nodiscard]] PassFullscreen TonemappingPass(RenderShaders& shaders, TextureId picture, std::optional<TextureId> output, std::optional<PixelRect> viewport,
                                             Tonemapping::Method method, const ViewColorGrading& grading, BlendMode blend);

// A camera's FXAA pass: the built-in shader (kFxaaFragmentSource) over viewport of output, sampling picture (bytes),
// fxaa's thresholds in its parameters, put on output by blend.
[[nodiscard]] PassFullscreen FxaaPass(RenderShaders& shaders, TextureId picture, std::optional<TextureId> output, std::optional<PixelRect> viewport,
                                      const Fxaa& fxaa, BlendMode blend);

// A camera's copy pass: the built-in shader (kCopyFragmentSource) over viewport of output, sampling picture (bytes), put
// on output by blend.
[[nodiscard]] PassFullscreen CopyPass(RenderShaders& shaders, TextureId picture, std::optional<TextureId> output, std::optional<PixelRect> viewport,
                                      BlendMode blend);

} // namespace GYO::Engine::Render
