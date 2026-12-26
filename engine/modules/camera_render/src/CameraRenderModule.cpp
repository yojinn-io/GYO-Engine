#include "engine/camera_render/CameraRenderModule.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "engine/base/Result.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/render/Bloom.hpp"
#include "engine/render/CameraHistory.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/DepthOfField.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/MotionBlur.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Prepass.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTargetCache.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render_world/RenderWorldModule.hpp"

namespace GYO::Engine::CameraRender {

namespace {

using SystemResult = Base::Result<void, Kernel::KernelError>;

// Before ExtractCameras: a render target of the render World for each of the source's (render-pipeline declaration
// section 13; Bevy's prepare_assets makes the GpuImage of a target image keyed by its id, render_asset.rs:393).
struct ExtractCamerasSystem final {
    static constexpr std::string_view kName = "ExtractCameras";
};
struct ExtractCameraMotionSystem final {
    static constexpr std::string_view kName = "ExtractCameraMotion";
};
struct ExtractDepthOfFieldSystem final {
    static constexpr std::string_view kName = "ExtractDepthOfField";
};

SystemResult ExtractRenderTargets(Kernel::ExtractRes<Render::RenderTargets> source, Kernel::ExtractRes<Camera::CameraTargetSizes> sizes,
                                  Kernel::ResMut<Render::RenderTextures> textures, Kernel::ResMut<Render::TargetTextures> mapped) {
    // The main target's size the source's cameras computed with (window_camera writes the window's): the size of the
    // targets that follow it, decided here on the data side (render-pipeline declaration 14.11).
    std::optional<Render::TargetSize> main;
    if (sizes.Present()) {
        if (const Camera::TargetSize* size = sizes->Find(Camera::kMainTarget);
            size != nullptr && size->physicalSize.x > 0 && size->physicalSize.y > 0) {
            main = Render::TargetSize{static_cast<std::uint32_t>(size->physicalSize.x), static_cast<std::uint32_t>(size->physicalSize.y)};
        }
    }
    textures.Get().SetMainSize(main);
    Render::SyncTargetTextures(source.Present() ? &*source : nullptr, textures.Get(), mapped.Get());
    return {};
}

// Each camera's ExtractedCamera::undrawnTargets, the cameras in the order they draw. A camera before it that clears drew
// its target whatever it saw; one that does not clear may draw nothing, and so is not counted on (what it draws over is
// retained once a frame drew it).
void FindUndrawnTargets(std::vector<Render::ExtractedCamera>& cameras, const std::vector<Render::TextureId>& retained,
                        const Render::TargetTextures& mapped) {
    std::vector<Render::TextureId> drawn = retained;
    for (Render::ExtractedCamera& camera : cameras) {
        for (const Render::TargetTextures::Entry& entry : mapped.entries) {
            const bool ready = std::find(drawn.begin(), drawn.end(), entry.texture) != drawn.end();
            if (!ready || camera.target == entry.texture) camera.undrawnTargets.push_back(entry.texture);
        }
        if (camera.target && camera.clear) drawn.push_back(*camera.target);
    }
}

SystemResult ExtractCameras(Kernel::Extract<Kernel::Read<Camera::Camera>> cameras,
                            Kernel::Extract<Kernel::Read<Camera::ComputedCamera>> computed,
                            Kernel::Extract<Kernel::Read<Camera::CameraTarget>> targets,
                            Kernel::Extract<Kernel::Read<Camera::CameraView>> views,
                            Kernel::Extract<Kernel::Read<Camera::Camera2d>> markers2d,
                            Kernel::Extract<Kernel::Read<Camera::Camera3d>> markers3d,
                            Kernel::Extract<Kernel::Read<Render::ClearColorConfig>> clears,
                            Kernel::Extract<Kernel::Read<Render::RenderLayers>> layers,
                            Kernel::Extract<Kernel::Read<Render::Camera3dDepth>> depths,
                            Kernel::Extract<Kernel::Read<Render::CulledEntities>> culled,
                            Kernel::Extract<Kernel::Read<Render::TargetUpdate>> updates,
                            Kernel::ExtractRes<Render::ClearColor> clearColor, Kernel::Res<Render::TargetTextures> mapped,
                            Kernel::Res<Render::RenderTextures> textures, Kernel::ResMut<Render::ExtractedCameras> out,
                            Kernel::ResMut<Render::CameraPasses> passes) {
    // Each camera that draws, and whether it waits (Disabled, its target with a picture: it draws only when another
    // camera draws its target); each render target a camera names, and whether one of them draws on it this frame
    // (render-pipeline declaration 14.11: the decision is the target's).
    std::vector<std::pair<Render::ExtractedCamera, bool>> list;
    std::vector<std::pair<Render::TextureId, bool>> named;
    const auto name = [&](const Render::TextureId texture, const bool drawing) {
        const auto it = std::find_if(named.begin(), named.end(), [&](const auto& n) { return n.first == texture; });
        if (it == named.end()) {
            named.emplace_back(texture, drawing);
        } else {
            it->second = it->second || drawing;
        }
    };
    const Render::Color8 defaultClear = clearColor.Present() ? clearColor->color : Render::ClearColor{}.color;
    cameras.ForEach([&](const Kernel::EntityId id, const Camera::Camera& camera) {
        // The pass target its CameraTarget maps to; a target the source has none for (let go after the camera was
        // computed) is nothing to draw on.
        const Camera::CameraTarget* target = targets.Get(id);
        std::optional<Render::TextureId> passTarget;
        if (target != nullptr && *target != Camera::kMainTarget) {
            const Render::TextureId* made = mapped->Find(*target);
            if (made == nullptr) return;
            passTarget = *made;
        }
        // Not drawing this frame: inactive, its projection or view not valid.
        const Camera::ComputedCamera* c = computed.Get(id);
        const Camera::CameraView* v = views.Get(id);
        const bool drawable = camera.active && c != nullptr && c->valid && v != nullptr && v->valid;
        // Waiting: its TargetUpdate says not to draw this frame and its target has a picture to stand for this frame's
        // (one with none is drawn: the camera draws as one updating every frame; the main target keeps none).
        const Render::TargetUpdate* update = updates.Get(id);
        const bool waits = update != nullptr && update->mode == Render::TargetUpdate::Mode::Disabled && textures->HasPicture(passTarget);
        if (passTarget) name(*passTarget, drawable && !waits);
        if (!drawable) return;
        Render::ExtractedCamera e;
        e.entity = id;
        e.order = camera.order;
        e.target = passTarget;
        e.computed = *c;
        e.view = *v;
        e.is2d = markers2d.Contains(id);
        e.is3d = markers3d.Contains(id);
        const Render::ClearColorConfig* clear = clears.Get(id);
        const Render::ClearColorConfig config = clear != nullptr ? *clear : Render::ClearColorConfig{};
        switch (config.mode) {
        case Render::ClearColorConfig::Mode::Default: e.clear = defaultClear; break;
        case Render::ClearColorConfig::Mode::Custom: e.clear = config.color; break;
        case Render::ClearColorConfig::Mode::None: e.clear = std::nullopt; break;
        }
        const Render::RenderLayers* l = layers.Get(id);
        e.layers = l != nullptr ? l->mask : Render::RenderLayers{}.mask;
        const Render::Camera3dDepth* depth = depths.Get(id);
        e.clearDepth = depth != nullptr ? depth->clear : true;
        if (const Render::CulledEntities* culledHere = culled.Get(id)) e.culled = culledHere->entities;
        list.emplace_back(std::move(e), waits);
    });
    // A waiting camera is not extracted; on a target another camera draws, it draws.
    // Waiting goes by the picture (the backend's receipt: a camera that can draw draws one without it again);
    // retaining by what the program drew (an inactive camera cannot draw again: render-pipeline declaration 14.14).
    std::vector<Render::ExtractedCamera> drawing;
    for (auto& [e, waits] : list) {
        const auto on = std::find_if(named.begin(), named.end(), [&](const auto& n) { return e.target && n.first == *e.target; });
        if (!waits || (on != named.end() && on->second)) drawing.push_back(std::move(e));
    }
    // A target no camera clears this frame stands as a frame drew it, whether a camera still draws over it, none does or
    // none is left: retained (one never drawn at its size is not: a pass sampling it is RP-3's error; one drawn whose
    // picture the GPU did not get, the backend skips what samples it and counts).
    std::vector<Render::TextureId> retained;
    for (const Render::TargetTextures::Entry& entry : mapped->entries) {
        const bool cleared = std::any_of(drawing.begin(), drawing.end(), [&](const auto& e) { return e.clear && e.target == entry.texture; });
        if (!cleared && textures->WasDrawn(entry.texture)) retained.push_back(entry.texture);
    }
    // Entities come in ascending order; a stable sort by order keeps the entity order among equal orders.
    std::stable_sort(drawing.begin(), drawing.end(), [](const auto& a, const auto& b) { return a.order < b.order; });
    FindUndrawnTargets(drawing, retained, *mapped);
    passes.Get().byCamera.assign(drawing.size(), {});
    out.Get().retained = std::move(retained);
    out.Get().cameras = std::move(drawing);
    return {};
}

// After ExtractCameras: each drawing camera's curve, its exposure, its grading, its fog, its bloom, its anti-aliasing, its
// prepass and SSAO (C declaration 5.3; PrepassTargets, Prepass.hpp) and its pictures (render-pipeline
// declaration section 16, revision 16.8, and D declaration 2.3; CameraPictures, RenderTargets.hpp): a Camera3d with Hdr,
// Msaa above Off or Fxaa draws on a picture of its own; every 3D camera on a target such a camera draws on this frame
// with the same samples tests the one depth of that target and samples. Made by the render World itself, following
// their target's size; let go when no camera draws with them. A bloom's mip chain likewise (BloomTargets), sized by its
// viewport.
// Each 3D camera's motion (render-pipeline G declaration 2.3 points 1 to 4, widening D declaration 3.3 points 3 and 4;
// CameraHistory.hpp): a camera with TemporalAntiAliasing, MotionBlur or MotionVectorPrepass has its prepass write
// motion, unless its Msaa is above Off (its TAA and MotionBlur then not drawn: taaSkipped, motionBlurSkipped, counted;
// Bevy asks for Msaa::Off for TAA, bevy_anti_alias/src/taa/mod.rs:153); the others' histories brought in step
// (SyncCameraHistories, in the cameras' order, its CameraCut's reset) and their history, their TAA's jitter and views
// put on them. TAA and MotionBlur read and rewrite the camera's picture (postProcessed). A TAA history read this frame
// was drawn the frame before: retained (render-pipeline declaration 14.11). Before ExtractCameraSettings, whose picture
// and prepass needs follow it.
SystemResult ExtractCameraMotion(Kernel::Extract<Kernel::Read<Render::TemporalAntiAliasing>> taas, Kernel::Extract<Kernel::Read<Render::MotionBlur>> blurs,
                                 Kernel::Extract<Kernel::Read<Render::MotionVectorPrepass>> motionPrepasses,
                                 Kernel::Extract<Kernel::Read<Render::CameraCut>> cuts, Kernel::Extract<Kernel::Read<Render::Hdr>> hdr,
                                 Kernel::Extract<Kernel::Read<Render::Msaa>> msaas, Kernel::ResMut<Render::ExtractedCameras> cameras,
                                 Kernel::Res<Render::TargetTextures> targetTextures, Kernel::ResMut<Render::CameraHistories> histories,
                                 Kernel::ResMut<Render::RenderTextures> textures) {
    std::vector<Render::CameraHistoryNeed> needs;
    for (Render::ExtractedCamera& camera : cameras.Get().cameras) {
        if (!camera.is3d) continue;
        const Render::TemporalAntiAliasing* taa = taas.Get(camera.entity);
        const Render::MotionBlur* blur = blurs.Get(camera.entity);
        if (taa == nullptr && blur == nullptr && !motionPrepasses.Contains(camera.entity)) continue;
        const Render::Msaa* m = msaas.Get(camera.entity);
        const bool multisampled = Render::IsMultisampled(m != nullptr ? static_cast<std::uint32_t>(m->samples) : 1);
        camera.taaSkipped = taa != nullptr && multisampled;
        camera.motionBlurSkipped = blur != nullptr && multisampled;
        if (multisampled) continue;
        if (blur != nullptr) camera.motionBlur = *blur;
        camera.postProcessed = camera.postProcessed || taa != nullptr || blur != nullptr;
        const Render::CameraCut* cut = cuts.Get(camera.entity);
        const Camera::Viewport& vp = camera.computed.viewport;
        needs.push_back(Render::CameraHistoryNeed{camera.entity, camera.target, hdr.Contains(camera.entity), taa != nullptr, cut != nullptr && cut->reset,
                                                  camera.view.clipFromWorld, camera.computed.clipFromView, camera.view.viewFromWorld,
                                                  Math::Vec2{static_cast<float>(vp.size.x), static_cast<float>(vp.size.y)}});
    }
    const std::vector<Render::SyncedCameraHistory> drawn = Render::SyncCameraHistories(needs, targetTextures->table, textures.Get(), histories.Get());
    std::size_t next = 0;
    for (Render::ExtractedCamera& camera : cameras.Get().cameras) {
        if (next == needs.size() || needs[next].camera != camera.entity) continue;
        camera.history = drawn[next].history;
        camera.taa = drawn[next].taa;
        ++next;
        if (camera.taa && !camera.taa->reset) cameras.Get().retained.push_back(camera.taa->read);
    }
    return {};
}

// Whether the camera's near plane is not across its view direction (PerspectiveProjection::nearClipPlane): its depth then
// depends on x and y too.
bool HasSlantedDepth(const Camera::ComputedCamera& camera) noexcept {
    return camera.clipFromView.values[2] != 0.0F || camera.clipFromView.values[6] != 0.0F;
}

// After ExtractCameras: each 3D camera's DepthOfField (render-pipeline G declaration 1.2 point 2; DepthOfField.hpp),
// its circle of confusion's scale from its projection; a camera with Msaa above Off or a slanted depth (its shader takes a depth
// for a view distance) does not draw it (depthOfFieldSkipped, counted); a camera drawing it has its picture read and rewritten (postProcessed). Before ExtractCameraSettings, whose
// picture need follows it (a System of its own, as ExtractCameraMotion: ExtractCameraSettings takes as many parameters as
// a System may).
SystemResult ExtractDepthOfField(Kernel::Extract<Kernel::Read<Render::DepthOfField>> dofs, Kernel::Extract<Kernel::Read<Render::Msaa>> msaas,
                                 Kernel::ResMut<Render::ExtractedCameras> cameras) {
    for (Render::ExtractedCamera& camera : cameras.Get().cameras) {
        const Render::DepthOfField* dof = dofs.Get(camera.entity);
        if (!camera.is3d || dof == nullptr) continue;
        const Render::Msaa* m = msaas.Get(camera.entity);
        camera.depthOfFieldSkipped = Render::IsMultisampled(m != nullptr ? static_cast<std::uint32_t>(m->samples) : 1);
        camera.depthOfFieldSkipped = camera.depthOfFieldSkipped || HasSlantedDepth(camera.computed);
        if (camera.depthOfFieldSkipped) continue;
        camera.depthOfField = Render::ViewDepthOfFieldOf(*dof, camera.computed.clipFromView);
        camera.postProcessed = true;
    }
    return {};
}

SystemResult ExtractCameraSettings(Kernel::Extract<Kernel::Read<Render::Hdr>> hdr, Kernel::Extract<Kernel::Read<Render::Tonemapping>> tonemappings,
                                   Kernel::Extract<Kernel::Read<Render::Exposure>> exposures, Kernel::Extract<Kernel::Read<Render::Msaa>> msaas,
                                   Kernel::Extract<Kernel::Read<Render::Fxaa>> fxaas, Kernel::Extract<Kernel::Read<Render::ColorGrading>> gradings,
                                   Kernel::Extract<Kernel::Read<Render::DistanceFog>> fogs, Kernel::Extract<Kernel::Read<Render::Bloom>> bloomSettings,
                                   Kernel::Extract<Kernel::Read<Render::DepthPrepass>> depthPrepasses,
                                   Kernel::Extract<Kernel::Read<Render::NormalPrepass>> normalPrepasses,
                                   Kernel::Extract<Kernel::Read<Render::ScreenSpaceAmbientOcclusion>> ssaos,
                                   Kernel::ResMut<Render::ExtractedCameras> cameras,
                                   Kernel::ResMut<Render::RenderTextures> textures, Kernel::ResMut<Render::CameraPictures> pictures,
                                   Kernel::ResMut<Render::BloomTargets> blooms, Kernel::ResMut<Render::PrepassTargets> prepasses) {
    std::vector<Render::CameraPictureNeed> needs;
    std::vector<Render::CameraDepthNeed> depthNeeds;
    std::vector<Render::PrepassNeed> prepassNeeds;
    for (Render::ExtractedCamera& camera : cameras.Get().cameras) {
        if (const Render::Tonemapping* t = tonemappings.Get(camera.entity)) camera.tonemapping = t->method;
        // The light its lit materials take (render-pipeline declaration 19.3 point 2).
        if (const Render::Exposure* e = exposures.Get(camera.entity)) camera.exposure = e->Scale();
        if (!camera.is3d) continue;
        camera.hdr = hdr.Contains(camera.entity);
        // Its grading and fog (render-pipeline D declaration 1.3 points 3 and 4), and its bloom with Hdr only (Bevy's
        // With<Hdr>, bevy_post_process/src/bloom/settings.rs:229).
        if (const Render::ColorGrading* g = gradings.Get(camera.entity)) camera.grading = Render::ViewColorGradingOf(*g);
        if (const Render::DistanceFog* f = fogs.Get(camera.entity)) camera.fog = Render::ViewFogOf(*f);
        if (const Render::Bloom* b = bloomSettings.Get(camera.entity); b != nullptr && camera.hdr) camera.bloom = *b;
        if (const Render::Fxaa* f = fxaas.Get(camera.entity)) camera.fxaa = *f;
        const Render::Msaa* m = msaas.Get(camera.entity);
        const std::uint32_t samples = m != nullptr ? static_cast<std::uint32_t>(m->samples) : 1;
        // A post-processing pass reading its picture (postProcessed: TAA, MotionBlur and DepthOfField, their own extract
        // Systems'; Fxaa) brings a picture; its motion (ExtractCameraMotion's history) a depth prepass with motion.
        const Camera::Viewport& vp = camera.computed.viewport;
        const Render::TargetSize viewport{static_cast<std::uint32_t>(vp.size.x), static_cast<std::uint32_t>(vp.size.y)};
        if (const auto need = Render::PictureNeedOf(camera.entity, camera.target, camera.hdr, samples, camera.fxaa.has_value() || camera.postProcessed)) {
            needs.push_back(*need);
        }
        // Its prepass and SSAO (C declaration 5.3 points 1 and 2): SSAO brings both prepasses, on the depth of its target;
        // motion the depth one and its motion target.
        if (const Render::ScreenSpaceAmbientOcclusion* a = ssaos.Get(camera.entity)) camera.ssao = *a;
        if (const auto need = Render::PrepassNeedOf(camera.entity, camera.target, samples, depthPrepasses.Contains(camera.entity),
                                                    normalPrepasses.Contains(camera.entity), camera.ssao.has_value(), viewport,
                                                    camera.history.has_value())) {
            camera.prepass = true;
            prepassNeeds.push_back(*need);
            depthNeeds.push_back(Render::CameraDepthNeed{camera.target, samples});
        }
    }
    Render::SyncCameraPictures(needs, textures.Get(), pictures.Get(), depthNeeds);
    Render::SyncPrepassTargets(prepassNeeds, textures.Get(), prepasses.Get());
    // Each bloom's mip chain, by its viewport (render-pipeline D declaration 1.3 point 2).
    std::vector<Render::BloomNeed> bloomNeeds;
    for (const Render::ExtractedCamera& camera : cameras.Read().cameras) {
        if (!camera.bloom) continue;
        const Camera::Viewport& vp = camera.computed.viewport;
        const Render::TargetSize viewport{static_cast<std::uint32_t>(vp.size.x), static_cast<std::uint32_t>(vp.size.y)};
        bloomNeeds.push_back(Render::BloomNeedOf(camera.entity, viewport, *camera.bloom));
    }
    Render::SyncBloomTargets(bloomNeeds, textures.Get(), blooms.Get());
    for (Render::ExtractedCamera& camera : cameras.Get().cameras) {
        if (!camera.is3d) continue;
        std::uint32_t samples = 1;
        if (const Render::CameraPictures::Picture* p = pictures.Read().Of(camera.entity)) {
            camera.picture = p->picture;
            samples = p->need.samples;
        }
        camera.depth = pictures.Read().DepthOf(camera.target, samples);
        if (const Render::BloomTargets::Chain* chain = blooms.Read().Of(camera.entity)) camera.bloomMips = chain->mips;
        if (const Render::PrepassTargets::Entry* prepass = prepasses.Read().Of(camera.entity)) {
            camera.normals = prepass->pictures.normals;
            camera.motion = prepass->pictures.motion;
            camera.ssaoPictures = prepass->pictures.ssao;
            camera.depthCopy = prepass->pictures.depthCopy;
        }
    }
    return {};
}

// The post-processing Systems (CameraRenderModule.hpp): each camera's passes of one kind in its PostProcess phase.
SystemResult QueueBloomPasses(Kernel::Res<Render::ExtractedCameras> cameras, Kernel::ResMut<Render::CameraPasses> passes,
                              Kernel::ResMut<Render::RenderShaders> shaders) {
    Render::CameraPasses& slots = passes.Get();
    for (std::size_t i = 0; i < cameras->cameras.size() && i < slots.byCamera.size(); ++i) {
        for (Render::PassFullscreen& pass : Render::BloomPasses(shaders.Get(), cameras->cameras[i])) {
            slots.byCamera[i][Render::CameraPhase::PostProcess].push_back(std::move(pass));
        }
    }
    return {};
}

using CameraPostProcessPass = std::optional<Render::PassFullscreen> (*)(Render::RenderShaders&, Render::ExtractedCamera&, Render::CameraPictures&,
                                                                         Render::RenderTextures&);

void QueuePostProcessWrites(const CameraPostProcessPass passOf, Render::ExtractedCameras& cameras, Render::CameraPasses& slots,
                            Render::RenderShaders& shaders, Render::CameraPictures& pictures, Render::RenderTextures& textures) {
    for (std::size_t i = 0; i < cameras.cameras.size() && i < slots.byCamera.size(); ++i) {
        if (std::optional<Render::PassFullscreen> pass = passOf(shaders, cameras.cameras[i], pictures, textures)) {
            slots.byCamera[i][Render::CameraPhase::PostProcess].push_back(std::move(*pass));
        }
    }
}

SystemResult QueueTaaPasses(Kernel::ResMut<Render::ExtractedCameras> cameras, Kernel::ResMut<Render::CameraPasses> passes,
                            Kernel::ResMut<Render::RenderShaders> shaders, Kernel::ResMut<Render::CameraPictures> pictures,
                            Kernel::ResMut<Render::RenderTextures> textures) {
    QueuePostProcessWrites(&Render::CameraTaaPass, cameras.Get(), passes.Get(), shaders.Get(), pictures.Get(), textures.Get());
    return {};
}

SystemResult QueueMotionBlurPasses(Kernel::ResMut<Render::ExtractedCameras> cameras, Kernel::ResMut<Render::CameraPasses> passes,
                                   Kernel::ResMut<Render::RenderShaders> shaders, Kernel::ResMut<Render::CameraPictures> pictures,
                                   Kernel::ResMut<Render::RenderTextures> textures) {
    QueuePostProcessWrites(&Render::CameraMotionBlurPass, cameras.Get(), passes.Get(), shaders.Get(), pictures.Get(), textures.Get());
    return {};
}

SystemResult QueueDepthOfFieldPasses(Kernel::ResMut<Render::ExtractedCameras> cameras, Kernel::ResMut<Render::CameraPasses> passes,
                                     Kernel::ResMut<Render::RenderShaders> shaders, Kernel::ResMut<Render::CameraPictures> pictures,
                                     Kernel::ResMut<Render::RenderTextures> textures, Kernel::ResMut<Render::RenderTargetCache> cache) {
    Render::CameraPasses& slots = passes.Get();
    std::vector<Render::ExtractedCamera>& list = cameras.Get().cameras;
    for (std::size_t i = 0; i < list.size() && i < slots.byCamera.size(); ++i) {
        for (Render::PassFullscreen& pass : Render::CameraDepthOfFieldPasses(shaders.Get(), list[i], pictures.Get(), textures.Get(), cache.Get())) {
            slots.byCamera[i][Render::CameraPhase::PostProcess].push_back(std::move(pass));
        }
    }
    return {};
}

SystemResult QueueTonemappingPasses(Kernel::ResMut<Render::ExtractedCameras> cameras, Kernel::ResMut<Render::CameraPasses> passes,
                                    Kernel::ResMut<Render::RenderShaders> shaders, Kernel::ResMut<Render::CameraPictures> pictures,
                                    Kernel::ResMut<Render::RenderTextures> textures) {
    QueuePostProcessWrites(&Render::CameraTonemappingPass, cameras.Get(), passes.Get(), shaders.Get(), pictures.Get(), textures.Get());
    return {};
}

SystemResult QueueFxaaPasses(Kernel::ResMut<Render::ExtractedCameras> cameras, Kernel::ResMut<Render::CameraPasses> passes,
                             Kernel::ResMut<Render::RenderShaders> shaders, Kernel::ResMut<Render::CameraPictures> pictures,
                             Kernel::ResMut<Render::RenderTextures> textures) {
    QueuePostProcessWrites(&Render::CameraFxaaPass, cameras.Get(), passes.Get(), shaders.Get(), pictures.Get(), textures.Get());
    return {};
}

SystemResult ComposeCameraPasses(Kernel::Res<Render::ExtractedCameras> cameras, Kernel::ResMut<Render::CameraPasses> passes,
                                 Kernel::ResMut<Render::RenderShaders> shaders, Kernel::ResMut<Render::RenderCommands> commands) {
    Render::ComposePasses(*cameras, passes.Get(), shaders.Get(), commands.Get());
    return {};
}

const CameraRenderOptions& OptionsOf(const CameraRenderOptions* given) {
    static const CameraRenderOptions defaults{};
    return given != nullptr ? *given : defaults;
}

} // namespace

void CameraRenderModule::Build(Orchestration::WorldSetup& setup) {
    const CameraRenderOptions& options = OptionsOf(setup.Options<CameraRenderOptions>());
    Kernel::Registrar& r = setup.Registrar();
    r.Resource<Render::ExtractedCameras>({.name = "ExtractedCameras"});
    r.Resource<Render::CameraPasses>({.name = "CameraPasses"});
    r.Resource<Render::TargetTextures>({.name = "TargetTextures"});
    r.Resource<Render::CameraPictures>({.name = "CameraPictures"});
    r.Resource<Render::BloomTargets>({.name = "BloomTargets"});
    r.Resource<Render::PrepassTargets>({.name = "PrepassTargets"});
    r.Resource<Render::CameraHistories>({.name = "CameraHistories"});
    Kernel::SystemOptions targetsExtract;
    targetsExtract.name = "ExtractRenderTargets";
    Kernel::Mount targetsMount;
    targetsMount.schedule = std::string(RenderWorld::kExtractSchedule);
    targetsMount.stage = std::string(RenderWorld::kExtractSchedule);
    targetsMount.before.push_back(ExtractCamerasSystem{});
    targetsExtract.mounts.push_back(std::move(targetsMount));
    r.AddSystem<&ExtractRenderTargets>(std::move(targetsExtract));
    Kernel::SystemOptions extract;
    extract.name = std::string(ExtractCamerasSystem::kName);
    Kernel::Mount mount;
    mount.schedule = std::string(RenderWorld::kExtractSchedule);
    mount.stage = std::string(RenderWorld::kExtractSchedule);
    extract.mounts.push_back(std::move(mount));
    r.AddSystem<&ExtractCameras>(std::move(extract));
    Kernel::SystemOptions hdrExtract;
    // A camera effect's own extract System, after ExtractCameras (whose ExtractedCamera it fills in).
    const auto cameraExtract = [&](const std::string_view name) {
        Kernel::Mount extractMount;
        extractMount.schedule = std::string(RenderWorld::kExtractSchedule);
        extractMount.stage = std::string(RenderWorld::kExtractSchedule);
        extractMount.after.push_back(ExtractCamerasSystem{});
        extractMount.before.push_back(ExtractCameraSettingsSystem{});
        Kernel::SystemOptions system;
        system.name = std::string(name);
        system.mounts.push_back(std::move(extractMount));
        return system;
    };
    r.AddSystem<&ExtractCameraMotion>(cameraExtract(ExtractCameraMotionSystem::kName));
    r.AddSystem<&ExtractDepthOfField>(cameraExtract(ExtractDepthOfFieldSystem::kName));
    hdrExtract.name = std::string(ExtractCameraSettingsSystem::kName);
    Kernel::Mount hdrMount;
    hdrMount.schedule = std::string(RenderWorld::kExtractSchedule);
    hdrMount.stage = std::string(RenderWorld::kExtractSchedule);
    hdrMount.after.push_back(ExtractCamerasSystem{});
    hdrExtract.mounts.push_back(std::move(hdrMount));
    r.AddSystem<&ExtractCameraSettings>(std::move(hdrExtract));
    // The post-processing Systems, chained in the compose stage before ComposeCameraPasses.
    const auto postProcess = [&](const std::string_view name, Kernel::Mount mount) {
        mount.schedule = options.schedule;
        mount.stage = options.composeStage;
        mount.before.push_back(ComposeCameraPassesSystem{});
        Kernel::SystemOptions system;
        system.name = std::string(name);
        system.mounts.push_back(std::move(mount));
        return system;
    };
    Kernel::Mount taaMount;
    r.AddSystem<&QueueTaaPasses>(postProcess(QueueTaaPassesSystem::kName, std::move(taaMount)));
    Kernel::Mount motionBlurMount;
    motionBlurMount.after.push_back(QueueTaaPassesSystem{});
    motionBlurMount.before.push_back(QueueBloomPassesSystem{});
    r.AddSystem<&QueueMotionBlurPasses>(postProcess(QueueMotionBlurPassesSystem::kName, std::move(motionBlurMount)));
    Kernel::Mount bloomMount;
    bloomMount.after.push_back(QueueTaaPassesSystem{});
    r.AddSystem<&QueueBloomPasses>(postProcess(QueueBloomPassesSystem::kName, std::move(bloomMount)));
    Kernel::Mount dofMount;
    dofMount.after.push_back(QueueBloomPassesSystem{});
    dofMount.before.push_back(QueueTonemappingPassesSystem{});
    r.AddSystem<&QueueDepthOfFieldPasses>(postProcess(QueueDepthOfFieldPassesSystem::kName, std::move(dofMount)));
    Kernel::Mount tonemappingMount;
    tonemappingMount.after.push_back(QueueBloomPassesSystem{});
    r.AddSystem<&QueueTonemappingPasses>(postProcess(QueueTonemappingPassesSystem::kName, std::move(tonemappingMount)));
    Kernel::Mount fxaaMount;
    fxaaMount.after.push_back(QueueTonemappingPassesSystem{});
    r.AddSystem<&QueueFxaaPasses>(postProcess(QueueFxaaPassesSystem::kName, std::move(fxaaMount)));
    Kernel::SystemOptions compose;
    compose.name = std::string(ComposeCameraPassesSystem::kName);
    Kernel::Mount composeMount;
    composeMount.schedule = options.schedule;
    composeMount.stage = options.composeStage;
    compose.mounts.push_back(std::move(composeMount));
    r.AddSystem<&ComposeCameraPasses>(std::move(compose));
    setup.Prepare([](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        if (world.Resource<Render::ExtractedCameras>() == nullptr) world.SetResource(Render::ExtractedCameras{});
        if (world.Resource<Render::CameraPasses>() == nullptr) world.SetResource(Render::CameraPasses{});
        if (world.Resource<Render::TargetTextures>() == nullptr) world.SetResource(Render::TargetTextures{});
        if (world.Resource<Render::CameraPictures>() == nullptr) world.SetResource(Render::CameraPictures{});
        if (world.Resource<Render::BloomTargets>() == nullptr) world.SetResource(Render::BloomTargets{});
        if (world.Resource<Render::PrepassTargets>() == nullptr) world.SetResource(Render::PrepassTargets{});
        if (world.Resource<Render::CameraHistories>() == nullptr) world.SetResource(Render::CameraHistories{});
        return {};
    });
}

} // namespace GYO::Engine::CameraRender
