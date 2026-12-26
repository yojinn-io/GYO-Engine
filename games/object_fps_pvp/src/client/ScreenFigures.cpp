#include "client/ScreenFigures.hpp"

#include "client/ModelDraw.hpp"
#include "client/ScreenBuilds.hpp"
#include "gyo/GameConfig.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/base/Log.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <cmath>
#include <optional>
#include <utility>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;
namespace WT = GYO::Engine::WorldTime;

namespace {

// The figures' world is the layout: one unit is one unit of the design canvas at z = 0, where they stand, x to the right
// and y up from the middle of the window. The camera looks along +Z from kDistance, so that the canvas' 1080 fill a small
// angle: figures at the sides are hardly seen from the side.
constexpr float kDesignHeight = 1080.0F;
constexpr float kDesignFov = Math::Pi * 25.0F / 180.0F;
const float kDistance = kDesignHeight / 2.0F / std::tan(kDesignFov / 2.0F);
// They face the camera, which looks along the yaw 0.
constexpr float kFacing = Math::Pi;
// Between one figure's idle and the next one's, so that they do not breathe together.
constexpr double kIdleApart = 1.7;

struct FigureModel final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const character::CharacterRig> rig;
    // The body's height in metres, as it stands in the world.
    float metres = 1.0F;
    A::Handle<GYO::Engine::Model::ModelData> body;
    character::KeptPoser poser;
    // Told once: the model is not the rig's.
    bool refused = false;
    // One for each place.
    std::vector<world::PlayerMotion> motions;
};

// A mesh of a figure's body.
struct FigurePart final {
    static constexpr bool kInSummary = false;
    std::size_t figure = 0;
    std::uint32_t mesh = 0;
};

// The camera shows as much of the canvas as the pages' layout does: the backdrop's, laid out in the same window.
K::SystemResult FitFigureCamera(K::Query<K::Read<Ui::UiRootState>> roots, K::Query<K::Write<C::Projection>> projections) {
    const auto* backdrop = roots.Get<Ui::UiRootState>(kBackdropRoot);
    const auto canvas = backdrop != nullptr ? Ui::CanvasFitOf(*backdrop) : std::nullopt;
    if (!canvas) return {};
    const float fov = 2.0F * std::atan(canvas->size.y / 2.0F / kDistance);
    auto projection = projections.GetMut<C::Projection>(kFigureCamera);
    if (!projection) return {};
    if (std::get<C::PerspectiveProjection>(projection.Read()).verticalFov == fov) return {};
    std::get<C::PerspectiveProjection>(projection.Get()).verticalFov = fov;
    return {};
}

T::Transform PlaceOf(const FigureModel& model, const FigurePlace& place) {
    // The body stands in metres at the origin; the place says how many units its height is.
    T::Transform at = FromSimilarity(character::BodyToWorld(*model.rig, {}, kFacing));
    const float unitsPerMetre = place.height / model.metres;
    at.scale = at.scale * unitsPerMetre;
    at.translation = at.translation * unitsPerMetre + Math::Vec3{place.x, -place.feet, 0.0F};
    return at;
}

K::SystemResult StandFigures(K::Res<WT::RealTime> time, K::Res<ScreenFigures> figures, K::Res<WA::AssetView> view, K::Res<WA::AssetRequests> requests,
                             K::ResMut<FigureModel> model, K::Query<K::Read<FigurePart>> parts, K::Query<K::Write<T::Transform>> transforms,
                             K::Query<K::Write<R::SkinPose>> poses,
                             K::Spawn<K::Bundle<R::Mesh3d, T::Transform, T::GlobalTransform, R::SkinPose, FigurePart>> spawn, K::Despawn despawn) {
    if (!model.Read().rig) return {};
    FigureModel& shown = model.Get();
    const character::CharacterRig& rig = *shown.rig;
    const GYO::Engine::Model::ModelData* body = view->Get(shown.body);
    // The poses are the rig's, read from the same file: another model's nodes cannot take them (nobody stands there).
    if (body == nullptr) return {};
    if (body->nodes.size() != rig.body->nodes.size()) {
        if (!std::exchange(shown.refused, true)) {
            Base::Log(Base::LogLevel::Warning, GYO_GAME_ID,
                      "figures: " + rig.bodyAssetId + " is not the model its rig was read from: nobody stands on the screen");
        }
        return {};
    }
    const std::vector<std::optional<FigurePlace>>& places = figures->places;
    shown.motions.resize(places.size());
    std::vector<T::Transform> at(places.size());
    std::vector<std::vector<Math::Matrix4>> nodes(places.size());
    character::BodyPoser& poser = character::PoserFor(shown.poser, shown.rig);
    for (std::size_t i = 0; i < places.size(); ++i) {
        if (!places[i]) continue;
        sim::AnimationInput idle;
        idle.seconds = static_cast<double>(time->elapsed) / 1e9 + static_cast<double>(i) * kIdleApart;
        character::AnimateBody(rig, shown.motions[i].locomotion, shown.motions[i].fades, idle, poser);
        character::PoseBody(rig, poser, nodes[i]);
        at[i] = PlaceOf(shown, *places[i]);
    }
    std::vector<bool> standing(places.size(), false);
    for (const K::EntityId id : parts.Entities()) {
        const FigurePart& part = *parts.Get<FigurePart>(id);
        if (part.figure >= places.size() || !places[part.figure]) {
            despawn.Entity(id);
            continue;
        }
        standing[part.figure] = true;
        if (auto transform = transforms.GetMut<T::Transform>(id)) transform.Get() = at[part.figure];
        if (auto pose = poses.GetMut<R::SkinPose>(id)) pose->nodes = nodes[part.figure];
    }
    for (std::size_t i = 0; i < places.size(); ++i) {
        for (std::uint32_t m = 0; places[i] && !standing[i] && m < body->meshes.size(); ++m) {
            auto spawned = spawn.New(MeshOf(shown.body, *body, m, *requests), at[i], T::GlobalTransform{}, R::SkinPose{nodes[i]}, FigurePart{i, m});
            if (!spawned) return Base::Err(std::move(spawned).error());
        }
    }
    return {};
}

// A camera of the screen: its order among the three, and whether it clears the window before it draws.
void PutCamera(K::World& world, const K::EntityId id, const std::int32_t order, const bool clears) {
    C::Camera camera;
    camera.order = order;
    world.Insert(id, camera);
    if (!clears) world.Insert(id, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
}

} // namespace

void BuildScreenFigures(O::WorldSetup& setup, const character::CharacterDefinition& player, std::vector<std::optional<FigurePlace>> places) {
    K::Registrar& r = setup.Registrar();
    r.Component<FigurePart>({.name = "object_fps_pvp.FigurePart"});
    r.Resource<ScreenFigures>({.name = "object_fps_pvp.ScreenFigures"});
    r.Resource<FigureModel>({.name = "object_fps_pvp.FigureModel"});
    r.AddSystem<&FitFigureCamera>(InScreenUpdate("object_fps_pvp.FitFigureCamera"));
    r.AddSystem<&StandFigures>(InScreenUpdate("object_fps_pvp.StandFigures"));
    setup.Prepare([rig = player.rig, metres = player.bodySize.height, places = std::move(places)](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        FigureModel model;
        model.rig = rig;
        model.metres = metres;
        const auto* requests = w.Resource<WA::AssetRequests>();
        if (rig) model.body = requests->Load<GYO::Engine::Model::ModelData>(A::AssetId(rig->bodyAssetId));
        w.SetResource(std::move(model));
        w.SetResource(ScreenFigures{places});

        PlaceScreenCamera(w, kBackdropCamera);
        PutCamera(w, kBackdropCamera, 0, true);
        Ui::UiRoot backdrop;
        backdrop.document = requests->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.backdrop"));
        backdrop.canvas = "backdrop";
        backdrop.camera = kBackdropCamera;
        backdrop.acceptsInput = false;
        w.Insert(kBackdropRoot, std::move(backdrop));
        w.Insert(kBackdropRoot, Ui::UiRootState{});
        w.Insert(kBackdropRoot, Ui::UiBindings{});

        C::PerspectiveProjection perspective;
        perspective.verticalFov = kDesignFov;
        perspective.nearClip = kDistance / 2.0F;
        perspective.farClip = kDistance * 2.0F;
        w.Insert(kFigureCamera, C::Camera3d{});
        w.Insert(kFigureCamera, C::CameraTarget{});
        w.Insert(kFigureCamera, C::Projection{perspective});
        w.Insert(kFigureCamera, C::ComputedCamera{});
        w.Insert(kFigureCamera, C::CameraView{});
        T::Transform eye;
        eye.translation = {0.0F, 0.0F, -kDistance};
        w.Insert(kFigureCamera, eye);
        w.Insert(kFigureCamera, T::GlobalTransform{T::ToMatrix(eye)});
        PutCamera(w, kFigureCamera, 1, false);

        PutCamera(w, kScreenCamera, 2, false);
        return {};
    });
}

} // namespace object_fps_pvp::client
