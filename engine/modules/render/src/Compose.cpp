// Composing a frame from its views (Compose.hpp).
#include "engine/render/Compose.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/base/Assert.hpp"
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

void Append(std::vector<RenderPass>& phase, RenderCommands& out) {
    for (RenderPass& pass : phase) out.passes.push_back(std::move(pass));
    phase.clear();
}

// The pass that puts a camera's current picture on its target over its viewport, replacing what is there when it is
// the first camera on the target and blending over it when it is not (Bevy's upscaling,
// bevy_core_pipeline/src/upscaling/mod.rs:70-78; premultiplied, as the picture holds: its draws start on transparent
// black, so a resolved or filtered edge is colour times coverage, which straight alpha would darken again; Q-D2R-1 A).
void AppendOutput(const ExtractedCamera& camera, const bool first, RenderShaders& shaders, RenderCommands& out) {
    const BlendMode blend = first ? BlendMode::Opaque : BlendMode::Premultiplied;
    const ColourSpace space = camera.hdr ? ColourSpace::Linear : ColourSpace::Encoded;
    out.passes.push_back(OutputPass(shaders, *CurrentPicture(camera), space, camera.target, PixelsOf(camera.computed.viewport), blend));
}

// The passes between a camera's phases where what it draws on changes (SurfaceOf): leaving its multisampled picture,
// the resolve into its picture; reaching its target, its output pass.
void AppendSurfaceChange(const ExtractedCamera& camera, const PhaseSurface from, const PhaseSurface to, const bool first, RenderShaders& shaders,
                         RenderCommands& out) {
    if (!camera.picture || from == to) return;
    if (from == PhaseSurface::Multisampled && camera.picture->multisampled) {
        out.passes.push_back(PassResolve{*camera.picture->multisampled, camera.picture->colour});
    }
    if (to == PhaseSurface::Target) AppendOutput(camera, first, shaders, out);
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
            out.passes.push_back(ClearOnly(camera.picture->multisampled.value_or(camera.picture->colour), camera.clear.value_or(kTransparentBlack)));
        }
        CameraPhases none;
        CameraPhases& phases = i < passes.byCamera.size() ? passes.byCamera[i] : none;
        PhaseSurface on = PhaseSurface::Multisampled;
        for (std::size_t k = 0; k < kCameraPhaseCount; ++k) {
            const auto phase = static_cast<CameraPhase>(k);
            AppendSurfaceChange(camera, on, SurfaceOf(phase), first, shaders, out);
            on = SurfaceOf(phase);
            Append(phases[phase], out);
        }
        AppendSurfaceChange(camera, on, PhaseSurface::Target, first, shaders, out);
    }
}

std::optional<TextureId> PhaseTarget(const ExtractedCamera& camera, const CameraPhase phase) noexcept {
    if (!camera.picture) return camera.target;
    switch (SurfaceOf(phase)) {
    case PhaseSurface::Multisampled: return camera.picture->multisampled.value_or(camera.picture->colour);
    case PhaseSurface::Picture: return CurrentPicture(camera);
    case PhaseSurface::Target: return camera.target;
    }
    return camera.target;
}

std::optional<TextureId> CurrentPicture(const ExtractedCamera& camera) noexcept {
    if (!camera.picture) return std::nullopt;
    if (camera.secondCurrent) return camera.picture->second;
    return camera.picture->colour;
}

std::optional<PostProcessWrite> TakePostProcessWrite(ExtractedCamera& camera, CameraPictures& pictures, RenderTextures& textures) {
    if (!camera.picture) return std::nullopt;
    CameraPictures::Picture* held = pictures.Of(camera.entity);
    GYO_ASSERT(held != nullptr && held->picture.colour == camera.picture->colour && "a camera's picture is the one CameraPictures holds for it");
    const TextureId second = TakeSecondPicture(*held, textures);
    camera.picture->second = second;
    const PostProcessWrite write = camera.secondCurrent ? PostProcessWrite{second, camera.picture->colour} : PostProcessWrite{camera.picture->colour, second};
    camera.secondCurrent = !camera.secondCurrent;
    return write;
}

PassFullscreen TonemappingPass(RenderShaders& shaders, const TextureId picture, std::optional<TextureId> output, std::optional<PixelRect> viewport,
                               const Tonemapping::Method method, const ViewColorGrading& grading, const BlendMode blend) {
    PassFullscreen pass = FullscreenPass(shaders, ShaderAbi::kTonemappingFragmentSource, picture, std::move(output), std::move(viewport), blend);
    SetParameters(pass, ShaderAbi::ToParameters(static_cast<std::uint8_t>(method), grading));
    return pass;
}

PassFullscreen FxaaPass(RenderShaders& shaders, const TextureId picture, const ColourSpace space, std::optional<TextureId> output,
                        std::optional<PixelRect> viewport, const Fxaa& fxaa, const BlendMode blend) {
    PassFullscreen pass = FullscreenPass(shaders, ShaderAbi::kFxaaFragmentSource, picture, std::move(output), std::move(viewport), blend);
    SetParameters(pass, ShaderAbi::ToFxaaParameters(static_cast<std::uint8_t>(fxaa.edgeThreshold), static_cast<std::uint8_t>(fxaa.edgeThresholdMin),
                                                    space == ColourSpace::Linear));
    return pass;
}

PassFullscreen CopyPass(RenderShaders& shaders, const TextureId picture, std::optional<TextureId> output, std::optional<PixelRect> viewport,
                        const BlendMode blend) {
    return FullscreenPass(shaders, ShaderAbi::kCopyFragmentSource, picture, std::move(output), std::move(viewport), blend);
}

PassFullscreen OutputPass(RenderShaders& shaders, const TextureId picture, const ColourSpace space, std::optional<TextureId> output,
                          std::optional<PixelRect> viewport, const BlendMode blend) {
    if (space == ColourSpace::Encoded) return CopyPass(shaders, picture, std::move(output), std::move(viewport), blend);
    return FullscreenPass(shaders, ShaderAbi::kOutputLinearFragmentSource, picture, std::move(output), std::move(viewport), blend);
}

std::optional<PassFullscreen> CameraTonemappingPass(RenderShaders& shaders, ExtractedCamera& camera, CameraPictures& pictures, RenderTextures& textures) {
    if (!camera.hdr || camera.tonemapping == Tonemapping::Method::None) return std::nullopt;
    const std::optional<PostProcessWrite> write = TakePostProcessWrite(camera, pictures, textures);
    if (!write) return std::nullopt;
    return TonemappingPass(shaders, write->source, write->destination, std::nullopt, camera.tonemapping, camera.grading, BlendMode::Opaque);
}

std::optional<PassFullscreen> CameraFxaaPass(RenderShaders& shaders, ExtractedCamera& camera, CameraPictures& pictures, RenderTextures& textures) {
    if (!camera.fxaa) return std::nullopt;
    const std::optional<PostProcessWrite> write = TakePostProcessWrite(camera, pictures, textures);
    if (!write) return std::nullopt;
    const ColourSpace space = camera.hdr ? ColourSpace::Linear : ColourSpace::Encoded;
    return FxaaPass(shaders, write->source, space, write->destination, std::nullopt, *camera.fxaa, BlendMode::Opaque);
}

} // namespace GYO::Engine::Render
