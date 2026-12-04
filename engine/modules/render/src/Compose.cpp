// Composing a frame from its views (Compose.hpp).
#include "engine/render/Compose.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

namespace {

// A camera's viewport in whole pixels of its target.
PixelRect PixelsOf(const Camera::Viewport& vp) noexcept {
    return PixelRect{static_cast<std::uint32_t>(vp.position.x), static_cast<std::uint32_t>(vp.position.y),
                     static_cast<std::uint32_t>(vp.size.x), static_cast<std::uint32_t>(vp.size.y)};
}

// A pass that only clears target, whole (a GPU clear).
Pass2D ClearOnly(const std::optional<TextureId>& target, const Color8 colour) {
    Pass2D pass;
    pass.target = target;
    pass.clear = colour;
    return pass;
}

void Append(const std::span<std::vector<RenderPass>> phases, RenderCommands& out) {
    for (std::vector<RenderPass>& phase : phases) {
        for (RenderPass& pass : phase) out.passes.push_back(std::move(pass));
        phase.clear();
    }
}

} // namespace

namespace {

// The passes that put a camera's picture on its target over its viewport, replacing what is there when it is the first
// camera on the target and blending over it (alpha) when it is not (Bevy's upscaling,
// bevy_core_pipeline/src/upscaling/mod.rs:70-78): Hdr, its tonemapping; Hdr and Fxaa, its tonemapping into its picture of
// bytes (whole: FXAA reads around each pixel), then its FXAA pass; Fxaa alone, its FXAA pass; else (Msaa alone) the copy
// pass (render-pipeline D declaration 2.3 point 2).
void AppendOutput(const ExtractedCamera& camera, const bool first, RenderShaders& shaders, RenderCommands& out) {
    const TextureId picture = *camera.picture;
    const PixelRect viewport = PixelsOf(camera.computed.viewport);
    const BlendMode blend = first ? BlendMode::Opaque : BlendMode::Alpha;
    if (camera.encoded) {
        out.passes.push_back(TonemappingPass(shaders, picture, *camera.encoded, std::nullopt, camera.tonemapping, BlendMode::Opaque));
        out.passes.push_back(FxaaPass(shaders, *camera.encoded, camera.target, viewport, camera.fxaa.value_or(Fxaa{}), blend));
    } else if (camera.hdr) {
        out.passes.push_back(TonemappingPass(shaders, picture, camera.target, viewport, camera.tonemapping, blend));
    } else if (camera.fxaa) {
        out.passes.push_back(FxaaPass(shaders, picture, camera.target, viewport, *camera.fxaa, blend));
    } else {
        out.passes.push_back(CopyPass(shaders, picture, camera.target, viewport, blend));
    }
}

PassFullscreen FullscreenPass(RenderShaders& shaders, const std::string_view source, const TextureId input, std::optional<TextureId> output,
                              std::optional<PixelRect> viewport, const BlendMode blend) {
    PassFullscreen pass;
    pass.target = std::move(output);
    pass.viewport = std::move(viewport);
    pass.shader = shaders.Named(ShaderAbi::ShaderName(source));
    pass.inputs = {input};
    pass.blend = blend;
    return pass;
}

template <class Parameters>
void SetParameters(PassFullscreen& pass, const Parameters& parameters) {
    pass.parameters.resize(sizeof(parameters));
    std::memcpy(pass.parameters.data(), &parameters, sizeof(parameters));
}

} // namespace

void ComposePasses(const ExtractedCameras& cameras, CameraPasses& passes, RenderShaders& shaders, RenderCommands& out) {
    out.retained.insert(out.retained.end(), cameras.retained.begin(), cameras.retained.end());
    for (RenderPass& pass : passes.beforeCameras) out.passes.push_back(std::move(pass));
    passes.beforeCameras.clear();
    // The targets of the cameras before this one (a camera that drew nothing still had its turn on its target).
    std::vector<std::optional<TextureId>> cameraTargets;
    for (std::size_t i = 0; i < cameras.cameras.size(); ++i) {
        const ExtractedCamera& camera = cameras.cameras[i];
        const bool first = std::find(cameraTargets.begin(), cameraTargets.end(), camera.target) == cameraTargets.end() &&
                           std::none_of(out.passes.begin(), out.passes.end(),
                                        [&](const RenderPass& pass) { return WritesOf(pass).WritesColour(camera.target); });
        cameraTargets.push_back(camera.target);
        // The camera's clear on its target. A later camera with a picture and a colour needs none: its picture is
        // cleared to the colour, and its output pass puts that opaque viewport over the target.
        if (camera.clear && first) {
            out.passes.push_back(ClearOnly(camera.target, *camera.clear));
        } else if (camera.clear && !camera.picture) {
            Pass2D clear;
            clear.target = camera.target;
            const Camera::Viewport& vp = camera.computed.viewport;
            clear.viewport = PixelsOf(vp);
            const auto w = static_cast<float>(vp.size.x);
            const auto h = static_cast<float>(vp.size.y);
            const Color8 c = *camera.clear;
            clear.vertices = {{{0.0F, 0.0F}, {}, c}, {{w, 0.0F}, {}, c}, {{w, h}, {}, c}, {{0.0F, h}, {}, c}};
            clear.indices = {0, 1, 2, 0, 2, 3};
            clear.draws.push_back(Draw2D{TextureId{}, BlendMode::Opaque, std::nullopt, 0, 6, 0});
            out.passes.push_back(std::move(clear));
        }
        // A camera's picture, its own, cleared whole every frame (drawn before its output pass samples it, RP-3): its
        // multisampled one when it has Msaa, which the resolve after its Transparent phase then writes whole into it.
        if (camera.picture) {
            out.passes.push_back(ClearOnly(camera.multisampled ? camera.multisampled : camera.picture, camera.clear.value_or(kTransparentBlack)));
        }
        CameraPhases none;
        CameraPhases& phases = i < passes.byCamera.size() ? passes.byCamera[i] : none;
        Append(phases.Through(CameraPhase::Transparent), out);
        if (camera.multisampled) out.passes.push_back(PassResolve{*camera.multisampled, *camera.picture});
        Append(phases.After(CameraPhase::Transparent).first(1), out);
        if (camera.picture) AppendOutput(camera, first, shaders, out);
        Append(phases.After(CameraPhase::PostProcess), out);
    }
}

std::optional<TextureId> PhaseTarget(const ExtractedCamera& camera, const CameraPhase phase) noexcept {
    if (!camera.picture || phase > CameraPhase::PostProcess) return camera.target;
    if (camera.multisampled && phase <= CameraPhase::Transparent) return camera.multisampled;
    return camera.picture;
}

PassFullscreen TonemappingPass(RenderShaders& shaders, const TextureId picture, std::optional<TextureId> output, std::optional<PixelRect> viewport,
                               const Tonemapping::Method method, const BlendMode blend) {
    PassFullscreen pass = FullscreenPass(shaders, ShaderAbi::kTonemappingFragmentSource, picture, std::move(output), std::move(viewport), blend);
    SetParameters(pass, ShaderAbi::ToParameters(static_cast<std::uint8_t>(method)));
    return pass;
}

PassFullscreen FxaaPass(RenderShaders& shaders, const TextureId picture, std::optional<TextureId> output, std::optional<PixelRect> viewport,
                        const Fxaa& fxaa, const BlendMode blend) {
    PassFullscreen pass = FullscreenPass(shaders, ShaderAbi::kFxaaFragmentSource, picture, std::move(output), std::move(viewport), blend);
    SetParameters(pass, ShaderAbi::ToFxaaParameters(static_cast<std::uint8_t>(fxaa.edgeThreshold), static_cast<std::uint8_t>(fxaa.edgeThresholdMin)));
    return pass;
}

PassFullscreen CopyPass(RenderShaders& shaders, const TextureId picture, std::optional<TextureId> output, std::optional<PixelRect> viewport,
                        const BlendMode blend) {
    return FullscreenPass(shaders, ShaderAbi::kCopyFragmentSource, picture, std::move(output), std::move(viewport), blend);
}

} // namespace GYO::Engine::Render
