#include "engine/world_render/WorldRenderModule.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Effects.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/transform/Transform.hpp"

namespace GYO::Engine::WorldRender {

namespace {

using SystemResult = Base::Result<void, Kernel::KernelError>;

// The ids this System wrote a size for, so a target let go has its size removed.
struct WrittenTargets {
    std::vector<std::uint32_t> ids;
};

// Each live target's size into CameraTargetSizes, in id order (a followed target's before its follower's), through
// camera's WriteTargetSize (written only when it differs); the sizes of targets let go are removed.
SystemResult WriteRenderTargetSizes(Kernel::Res<Render::RenderTargets> targets, Kernel::ResMut<Camera::CameraTargetSizes> sizes,
                                    Kernel::Local<WrittenTargets> written) {
    std::vector<std::uint32_t> now;
    now.reserve(targets->Live().size());
    for (const auto& [id, desc] : targets->Live()) {
        now.push_back(id);
        if (const std::optional<Camera::TargetSize> size = Render::TargetSizeOf(desc, sizes.Read())) {
            Camera::WriteTargetSize(sizes, Camera::CameraTarget{id}, *size);
        }
    }
    // Both lists are in id order.
    for (const std::uint32_t id : written->ids) {
        if (!std::binary_search(now.begin(), now.end(), id)) Camera::RemoveTargetSize(sizes, Camera::CameraTarget{id});
    }
    written->ids = std::move(now);
    return {};
}

// The cameras whose TargetUpdate was Once at the end of the last frame: the render World extracted them as Once (its
// extract reads the source as the source's frame left it).
struct SeenOnce final {
    static constexpr bool kInSummary = false;
    std::vector<Kernel::EntityId> cameras;
};

// At the end of the frame (Last): which cameras are Once now.
SystemResult NoteOnceUpdates(Kernel::Query<Kernel::Read<Render::TargetUpdate>> updates, Kernel::ResMut<SeenOnce> seen) {
    std::vector<Kernel::EntityId> cameras;
    updates.ForEach([&](const Kernel::EntityId id, const Render::TargetUpdate& update) {
        if (update.mode == Render::TargetUpdate::Mode::Once) cameras.push_back(id);
    });
    seen.Get().cameras = std::move(cameras);
    return {};
}

// At the start of the next frame (First): those still Once drew once; they are Disabled from now on (Godot writes
// VIEWPORT_UPDATE_DISABLED back after the update, servers/rendering/renderer_viewport.cpp:982-983).
SystemResult SettleOnceUpdates(Kernel::Query<Kernel::Write<Render::TargetUpdate>> updates, Kernel::Res<SeenOnce> seen) {
    updates.ForEach([&](const Kernel::EntityId id, Kernel::Mut<Render::TargetUpdate> update) {
        if (update.Read().mode != Render::TargetUpdate::Mode::Once) return;
        if (std::find(seen->cameras.begin(), seen->cameras.end(), id) == seen->cameras.end()) return;
        update.Get().mode = Render::TargetUpdate::Mode::Disabled;
    });
    return {};
}

// The cameras whose CameraCut had reset at the end of the last frame (render-pipeline G declaration 2.3 point 4, Q-G-1
// A; D declaration 3.3 point 2 for TAA's reset before it): the render World drew them reset, as it does a
// TargetUpdate::Once (SeenOnce).
struct SeenCameraCuts final {
    static constexpr bool kInSummary = false;
    std::vector<Kernel::EntityId> cameras;
};

// At the end of the frame (Last): which cameras cut now.
SystemResult NoteCameraCuts(Kernel::Query<Kernel::Read<Render::CameraCut>> cuts, Kernel::ResMut<SeenCameraCuts> seen) {
    std::vector<Kernel::EntityId> cameras;
    cuts.ForEach([&](const Kernel::EntityId id, const Render::CameraCut& cut) {
        if (cut.reset) cameras.push_back(id);
    });
    seen.Get().cameras = std::move(cameras);
    return {};
}

// At the start of the next frame (First): those still reset drew reset; their reset is false from now on (Bevy writes
// TAA's back while extracting, bevy_anti_alias/src/taa/mod.rs:151-160; here the source's own System, as an extract only
// reads).
SystemResult SettleCameraCuts(Kernel::Query<Kernel::Write<Render::CameraCut>> cuts, Kernel::Res<SeenCameraCuts> seen) {
    cuts.ForEach([&](const Kernel::EntityId id, Kernel::Mut<Render::CameraCut> cut) {
        if (!cut.Read().reset) return;
        if (std::find(seen->cameras.begin(), seen->cameras.end(), id) == seen->cameras.end()) return;
        cut.Get().reset = false;
    });
    return {};
}

// At the start of the frame (First), while the World has a camera with motion (TemporalAntiAliasing, MotionBlur or
// MotionVectorPrepass; G declaration 2.3 point 2): each Mesh3d's
// GlobalTransform and SkinPose as the last frame left them, into its PreviousGlobalTransform and PreviousSkinPose
// (inserted where it has none; D declaration 3.3 point 5; Bevy's update_previous_view_data and
// update_mesh_previous_global_transforms, bevy_render/src/camera/mod.rs and bevy_pbr/src/prepass/mod.rs, in PreUpdate).
// Without such a camera nothing is copied: a World without one pays nothing for it.
SystemResult KeepPreviousMeshes(Kernel::Query<Kernel::With<Render::TemporalAntiAliasing>> taas, Kernel::Query<Kernel::With<Render::MotionBlur>> blurs,
                                Kernel::Query<Kernel::With<Render::MotionVectorPrepass>> motionPrepasses,
                                Kernel::Query<Kernel::Read<Transform::GlobalTransform>, Kernel::With<Render::Mesh3d>> globals,
                                Kernel::Query<Kernel::Read<Render::SkinPose>, Kernel::With<Render::Mesh3d>> poses,
                                Kernel::Query<Kernel::Write<Render::PreviousGlobalTransform>> previousGlobals,
                                Kernel::Query<Kernel::Write<Render::PreviousSkinPose>> previousPoses,
                                Kernel::CommandsFor<Kernel::Inserts<Render::PreviousGlobalTransform, Render::PreviousSkinPose>, Kernel::Removes<>> commands) {
    if (taas.Count() == 0 && blurs.Count() == 0 && motionPrepasses.Count() == 0) return {};
    globals.ForEach([&](const Kernel::EntityId id, const Transform::GlobalTransform& global) {
        if (Kernel::Mut<Render::PreviousGlobalTransform> previous = previousGlobals.GetMut<Render::PreviousGlobalTransform>(id)) {
            previous.Get().matrix = global.matrix;
        } else {
            commands.Insert(id, Render::PreviousGlobalTransform{global.matrix});
        }
    });
    poses.ForEach([&](const Kernel::EntityId id, const Render::SkinPose& pose) {
        if (Kernel::Mut<Render::PreviousSkinPose> previous = previousPoses.GetMut<Render::PreviousSkinPose>(id)) {
            previous.Get().nodes = pose.nodes;
        } else {
            commands.Insert(id, Render::PreviousSkinPose{pose.nodes});
        }
    });
    return {};
}

const WorldRenderOptions& OptionsOf(const WorldRenderOptions* given) {
    static const WorldRenderOptions defaults{};
    return given != nullptr ? *given : defaults;
}

} // namespace

void WorldRenderModule::Build(Orchestration::WorldSetup& setup) {
    const WorldRenderOptions& options = OptionsOf(setup.Options<WorldRenderOptions>());
    Kernel::Registrar& r = setup.Registrar();
    r.Component<Render::Sprite>({.name = "Sprite"});
    r.Component<Render::Shape2d>({.name = "Shape2d"});
    r.Component<Render::Mesh3d>({.name = "Mesh3d"});
    r.Component<Render::MeshMaterial3d>({.name = "MeshMaterial3d"});
    r.Component<Render::ParticleEmitter>({.name = "ParticleEmitter"});
    r.Component<Render::Trail>({.name = "Trail"});
    r.Component<Render::EffectMaterial3d>({.name = "EffectMaterial3d"});
    r.Component<Render::SkinPose>({.name = "SkinPose"});
    r.Component<Render::Camera3dDepth>({.name = "Camera3dDepth"});
    r.Component<Render::RenderLayers>({.name = "RenderLayers"});
    r.Component<Render::Aabb>({.name = "Aabb"});
    r.Component<Render::NoFrustumCulling>({.name = "NoFrustumCulling"});
    r.Component<Render::VisibilityRange>({.name = "VisibilityRange"});
    r.Component<Render::CulledEntities>({.name = "CulledEntities"});
    r.Component<Render::ClearColorConfig>({.name = "ClearColorConfig"});
    r.Component<Render::TargetUpdate>({.name = "TargetUpdate"});
    r.Component<Render::Hdr>({.name = "Hdr"});
    r.Component<Render::Tonemapping>({.name = "Tonemapping"});
    r.Component<Render::Exposure>({.name = "Exposure"});
    r.Component<Render::Msaa>({.name = "Msaa"});
    r.Component<Render::Fxaa>({.name = "Fxaa"});
    r.Component<Render::DepthPrepass>({.name = "DepthPrepass"});
    r.Component<Render::NormalPrepass>({.name = "NormalPrepass"});
    r.Component<Render::ScreenSpaceAmbientOcclusion>({.name = "ScreenSpaceAmbientOcclusion"});
    r.Component<Render::Skybox>({.name = "Skybox"});
    r.Component<Render::EnvironmentMapLight>({.name = "EnvironmentMapLight"});
    r.Component<Render::TemporalAntiAliasing>({.name = "TemporalAntiAliasing"});
    r.Component<Render::CameraCut>({.name = "CameraCut"});
    r.Component<Render::MotionBlur>({.name = "MotionBlur"});
    r.Component<Render::MotionVectorPrepass>({.name = "MotionVectorPrepass"});
    r.Component<Render::PreviousGlobalTransform>({.name = "PreviousGlobalTransform"});
    r.Component<Render::PreviousSkinPose>({.name = "PreviousSkinPose"});
    r.Component<Render::Bloom>({.name = "Bloom"});
    r.Component<Render::DepthOfField>({.name = "DepthOfField"});
    r.Component<Render::DistanceFog>({.name = "DistanceFog"});
    r.Component<Render::ColorGrading>({.name = "ColorGrading"});
    r.Component<Render::DirectionalLight>({.name = "DirectionalLight"});
    r.Component<Render::PointLight>({.name = "PointLight"});
    r.Component<Render::SpotLight>({.name = "SpotLight"});
    r.Component<Render::AmbientLight>({.name = "AmbientLight"});
    r.Component<Render::CascadeShadowConfig>({.name = "CascadeShadowConfig"});
    r.Component<Render::NotShadowCaster>({.name = "NotShadowCaster"});
    r.Component<Render::NotShadowReceiver>({.name = "NotShadowReceiver"});
    r.Component<Render::ShadowFilteringMethod>({.name = "ShadowFilteringMethod"});
    r.Resource<Render::DirectionalLightShadowMap>({.name = "DirectionalLightShadowMap"});
    r.Resource<Render::PointLightShadowMap>({.name = "PointLightShadowMap"});
    r.Resource<Render::ClearColor>({.name = "ClearColor"});
    r.Resource<Render::GlobalAmbientLight>({.name = "GlobalAmbientLight"});
    r.Resource<Render::RenderTargets>({.name = "RenderTargets"});
    r.Resource<SeenOnce>({.name = "SeenOnce"});
    r.Resource<SeenCameraCuts>({.name = "SeenCameraCuts"});
    Kernel::SystemOptions write;
    write.name = "WriteRenderTargetSizes";
    Kernel::Mount mount;
    mount.schedule = options.schedule;
    mount.stage = options.stage;
    mount.before.push_back(Camera::UpdateSet{});
    write.mounts.push_back(std::move(mount));
    r.AddSystem<&WriteRenderTargetSizes>(std::move(write));
    Kernel::SystemOptions once;
    once.name = "SettleOnceUpdates";
    Kernel::Mount onceMount;
    onceMount.schedule = options.schedule;
    onceMount.stage = options.settleOnceStage;
    once.mounts.push_back(std::move(onceMount));
    r.AddSystem<&SettleOnceUpdates>(std::move(once));
    Kernel::SystemOptions note;
    note.name = "NoteOnceUpdates";
    Kernel::Mount noteMount;
    noteMount.schedule = options.schedule;
    noteMount.stage = options.noteOnceStage;
    note.mounts.push_back(std::move(noteMount));
    r.AddSystem<&NoteOnceUpdates>(std::move(note));
    Kernel::SystemOptions settleCuts;
    settleCuts.name = "SettleCameraCuts";
    Kernel::Mount settleCutsMount;
    settleCutsMount.schedule = options.schedule;
    settleCutsMount.stage = options.settleOnceStage;
    settleCuts.mounts.push_back(std::move(settleCutsMount));
    r.AddSystem<&SettleCameraCuts>(std::move(settleCuts));
    Kernel::SystemOptions noteCuts;
    noteCuts.name = "NoteCameraCuts";
    Kernel::Mount noteCutsMount;
    noteCutsMount.schedule = options.schedule;
    noteCutsMount.stage = options.noteOnceStage;
    noteCuts.mounts.push_back(std::move(noteCutsMount));
    r.AddSystem<&NoteCameraCuts>(std::move(noteCuts));
    Kernel::SystemOptions keep;
    keep.name = "KeepPreviousMeshes";
    Kernel::Mount keepMount;
    keepMount.schedule = options.schedule;
    keepMount.stage = options.settleOnceStage;
    keep.mounts.push_back(std::move(keepMount));
    r.AddSystem<&KeepPreviousMeshes>(std::move(keep));
    setup.Prepare([](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        if (world.Resource<Render::ClearColor>() == nullptr) world.SetResource(Render::ClearColor{});
        if (world.Resource<Render::GlobalAmbientLight>() == nullptr) world.SetResource(Render::GlobalAmbientLight{});
        if (world.Resource<Render::RenderTargets>() == nullptr) world.SetResource(Render::RenderTargets{});
        if (world.Resource<SeenOnce>() == nullptr) world.SetResource(SeenOnce{});
        if (world.Resource<SeenCameraCuts>() == nullptr) world.SetResource(SeenCameraCuts{});
        return {};
    });
}

} // namespace GYO::Engine::WorldRender
