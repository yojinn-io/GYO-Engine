#include "editor/assets/gui/Stage.hpp"

#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/StandardMaterial.hpp"

#include <memory>
#include <string>

namespace editor::assets::gui {

namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
using editor::gui::CameraPicture;

namespace {

// The first is everything's that says none.
constexpr std::uint32_t kBefore = 1U << 1U;
constexpr std::uint32_t kAfter = 1U << 2U;

R::Mesh3d MeshOf(const Standing& one) {
    R::Mesh3d mesh;
    mesh.model = one.model;
    mesh.mesh = one.mesh;
    mesh.image = one.image;
    mesh.color = one.color;
    return mesh;
}

R::MeshMaterial3d MaterialOf(const Standing& one) {
    if (!one.isLit) return {};
    R::StandardMaterial material;
    material.baseColorTexture = one.image;
    material.cull = R::CullMode::None;
    material.perceptualRoughness = 0.9F;
    return {.material = std::make_shared<const R::Material3d>(R::StandardMaterialOf(material))};
}

} // namespace

struct StageSystems final {
    static K::SystemResult ShowStanding(K::ResMut<Stage> resource,
                                        K::Spawn<K::Bundle<T::Transform, R::Mesh3d, R::MeshMaterial3d, R::RenderLayers, R::NoFrustumCulling, R::SkinPose>> spawn,
                                        K::Spawn<K::Bundle<T::Transform, R::DirectionalLight, R::RenderLayers>> light,
                                        K::Query<K::Write<T::Transform>, K::With<R::DirectionalLight>> lights,
                                        K::Query<K::Write<R::SkinPose>> posed, K::Despawn despawn) {
        Stage& stage = resource.Get();
        // It goes with the eye: no side that is looked at is dark.
        const T::Transform from = stage.before.eye ? stage.before.eye->at : T::Transform{};
        if (!stage.light_) {
            auto id = light.New(from, R::DirectionalLight{}, R::RenderLayers{kBefore | kAfter});
            if (!id) return Base::Err(std::move(id).error());
            stage.light_ = *id;
        } else if (stage.before.eye && lights.Contains(*stage.light_)) {
            *lights.GetMut<T::Transform>(*stage.light_) = from;
        }
        const auto poseOf = [&](const Standing& one) { return one.pose && *one.pose < stage.poses_.size() ? stage.poses_[*one.pose] : Pose(); };
        if (!std::exchange(stage.isNew_, false)) {
            for (std::size_t at = 0; at < stage.entities_.size(); ++at) {
                if (stage.standing_[at].pose && posed.Contains(stage.entities_[at])) posed.GetMut<R::SkinPose>(stage.entities_[at])->nodes = poseOf(stage.standing_[at]);
            }
            return {};
        }
        for (const K::EntityId entity : std::exchange(stage.entities_, {})) despawn.Entity(entity);
        for (const Standing& one : stage.standing_) {
            const R::RenderLayers seenBy{(one.isBefore ? kBefore : 0U) | (one.isAfter ? kAfter : 0U)};
            auto id = spawn.New(one.at, MeshOf(one), MaterialOf(one), seenBy, R::NoFrustumCulling{}, R::SkinPose{poseOf(one)});
            if (!id) return Base::Err(std::move(id).error());
            stage.entities_.push_back(*id);
        }
        return {};
    }

    static K::SystemResult PlaceCameras(K::ResMut<Stage> stage, K::ResMut<R::RenderTargets> targets, CameraPicture::Spawn spawn, CameraPicture::Cameras cameras) {
        if (auto placed = stage.Get().before.Place(targets.Get(), spawn, cameras, R::RenderLayers{kBefore}); !placed) return placed;
        return stage.Get().after.Place(targets.Get(), spawn, cameras, R::RenderLayers{kAfter});
    }
};

void AddStage(O::WorldSetup& setup, const K::OrderTarget& window) {
    K::Registrar& registrar = setup.Registrar();
    registrar.Resource<Stage>({.name = "editor.Stage"});
    const auto after = [&](std::string name) {
        K::SystemOptions options;
        options.name = std::move(name);
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::update);
        mount.after = {window};
        options.mounts.push_back(std::move(mount));
        return options;
    };
    registrar.AddSystem<&StageSystems::ShowStanding>(after("editor.ShowStanding"));
    registrar.AddSystem<&StageSystems::PlaceCameras>(after("editor.PlaceStageCameras"));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(Stage{});
        return {};
    });
}

} // namespace editor::assets::gui
