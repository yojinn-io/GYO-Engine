#include "client/RoundFigure.hpp"

#include "client/ModelDraw.hpp"
#include "client/FrameEntities.hpp"
#include "client/Pages.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace SM = GYO::Engine::StateMachine;
namespace T = GYO::Engine::Transform;
namespace WA = GYO::Engine::WorldAsset;

namespace {

// The page's ground (pvp_result.json has none of its own: this camera's clear colour shows through it).
constexpr R::Color8 kGround{21, 36, 48, 255};
// Where the camera stands before the figure's feet: a person's 1.8 m takes the middle 60 % of the picture's height, its
// feet above the name the page writes under it: the figure is drawn by the picture's height whatever its shape, so the
// page puts the name at a share of that height too (round_player's anchor), below the nearer boot. A narrow view, so that a figure this near is not drawn out of shape.
constexpr float kFigureFov = Math::Pi * 25.0F / 180.0F;
constexpr float kFigureDistance = 6.7F;
constexpr float kFigureHeight = 0.8F;

// A mesh of the figure.
struct FigurePart final {
    static constexpr bool kInSummary = false;
};

K::SystemResult EnterRoundFigure(K::Res<world::GameRules> rules, K::Res<WA::AssetRequests> requests, K::Res<WA::AssetView> assets,
                                 K::Query<K::Read<EyeCamera>> eyes, K::Query<K::Write<C::Camera>> cameras,
                                 K::Spawn<K::Bundle<R::Mesh3d, T::Transform, T::GlobalTransform, R::SkinPose, R::RenderLayers, FigurePart>> spawn) {
    for (const K::EntityId eye : eyes.Entities()) {
        if (auto camera = cameras.GetMut<C::Camera>(eye)) camera->active = false;
    }
    if (auto camera = cameras.GetMut<C::Camera>(kRoundFigureCamera)) camera->active = true;
    const std::shared_ptr<const character::CharacterRig>& rig = rules->characters.Player().rig;
    if (!rig) return {};
    // The game has it loaded (its readiness waited for it); one that failed: the page without a figure.
    const auto handle = requests->Load<GYO::Engine::Model::ModelData>(A::AssetId(rig->bodyAssetId));
    const GYO::Engine::Model::ModelData* body = assets->Get(handle);
    if (body == nullptr) return {};
    world::PlayerMotion motion;
    character::KeptPoser kept;
    character::BodyPoser& poser = character::PoserFor(kept, rig);
    R::SkinPose pose;
    character::AnimateBody(*rig, motion.locomotion, motion.fades, sim::AnimationInput{}, poser);
    character::PoseBody(*rig, poser, pose.nodes);
    const T::Transform at = FromSimilarity(character::BodyToWorld(*rig, {}, 0.0F));
    for (std::uint32_t m = 0; m < body->meshes.size(); ++m) {
        auto spawned = spawn.New(MeshOf(handle, *body, m, *requests), T::Transform{at}, T::GlobalTransform{T::ToMatrix(at)}, R::SkinPose{pose},
                                 R::RenderLayers{1U << kRoundFigureLayer}, FigurePart{});
        if (!spawned) return Base::Err(std::move(spawned).error());
    }
    return {};
}

K::SystemResult ExitRoundFigure(K::Query<K::Read<EyeCamera>> eyes, K::Query<K::Write<C::Camera>> cameras, K::Query<K::Read<FigurePart>> parts,
                                K::Despawn despawn) {
    if (auto camera = cameras.GetMut<C::Camera>(kRoundFigureCamera)) camera->active = false;
    for (const K::EntityId eye : eyes.Entities()) {
        if (auto camera = cameras.GetMut<C::Camera>(eye)) camera->active = true;
    }
    for (const K::EntityId part : parts.Entities()) despawn.Entity(part);
    return {};
}

} // namespace

void BuildRoundFigure(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<FigurePart>({.name = "object_fps_pvp.FigurePart"});
    r.AddSystem<&EnterRoundFigure>(OnState("object_fps_pvp.EnterRoundFigure", SM::EnterScheduleName(GamePage::Round)));
    r.AddSystem<&ExitRoundFigure>(OnState("object_fps_pvp.ExitRoundFigure", SM::ExitScheduleName(GamePage::Round)));
}

void PrepareRoundFigure(K::World& world) {
    // Before the figure, which looks along +Z, and turned to it.
    T::Transform at;
    at.translation = {0.0F, kFigureHeight, kFigureDistance};
    at.rotation = Math::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, Math::Pi);
    world.Insert(kRoundFigureCamera, at);
    world.Insert(kRoundFigureCamera, T::GlobalTransform{T::ToMatrix(at)});
    C::Camera camera;
    camera.active = false;
    world.Insert(kRoundFigureCamera, camera);
    world.Insert(kRoundFigureCamera, C::Camera3d{});
    world.Insert(kRoundFigureCamera, C::CameraTarget{});
    C::PerspectiveProjection view;
    view.verticalFov = kFigureFov;
    world.Insert(kRoundFigureCamera, C::Projection{view});
    world.Insert(kRoundFigureCamera, C::ComputedCamera{});
    world.Insert(kRoundFigureCamera, C::CameraView{});
    world.Insert(kRoundFigureCamera, R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, kGround});
    world.Insert(kRoundFigureCamera, R::RenderLayers{1U << kRoundFigureLayer});
}

} // namespace object_fps_pvp::client
