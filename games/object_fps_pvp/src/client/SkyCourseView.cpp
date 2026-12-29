#include "client/SkyCourseView.hpp"

#include "client/BoxModel.hpp"
#include "client/FrameEntities.hpp"
#include "client/SkyView.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/present/SkyCourse.hpp"

#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace WA = GYO::Engine::WorldAsset;

namespace {

// How far before the camera the box's place is: further than anything of an arena.
constexpr float kBehindAll = 1000.0F;

// The moment of the round that is shown (none: nothing yet).
struct ShownMoment final {
    std::optional<float> progress;
    double limitSeconds = 1.0;
};

// The leg's time limit (1 without one: the moment stays 0, so any does).
double LimitSecondsOf(const ClientView& sim) noexcept {
    if (!sim.limitTick || *sim.limitTick <= sim.startTick || sim.stepNanoseconds == 0) return 1.0;
    return static_cast<double>(*sim.limitTick - sim.startTick) * static_cast<double>(sim.stepNanoseconds) / 1e9;
}

// The material as its file gives it, with the numbers of a moment.
std::shared_ptr<const R::Material3d> WithNumbers(R::Material3d material, std::vector<present::SkyNumbers> numbers) {
    std::vector<R::NamedParameter> named;
    if (auto* own = std::get_if<std::vector<R::NamedParameter>>(&material.parameters)) named = std::move(*own);
    for (present::SkyNumbers& number : numbers) named.push_back({std::move(number.name), std::move(number.values)});
    material.parameters = std::move(named);
    return std::make_shared<const R::Material3d>(std::move(material));
}

K::SystemResult ShowSkyBox(K::Res<ClientSky> sky, K::Res<ClientView> sim, K::Res<TimeUp> timeUp, K::Res<WA::AssetView> view, K::Local<ShownMoment> shown,
                           K::Query<K::Write<T::Transform>> placed, K::Query<K::Write<R::MeshMaterial3d>, K::Write<R::RenderLayers>> drawn) {
    if (sky->course.empty()) return {};
    const auto camera = placed.GetMut<T::Transform>(kCamera);
    auto place = placed.GetMut<T::Transform>(kSkyBox);
    if (camera && place) {
        place->translation = camera.Read().translation + Math::Rotate(camera.Read().rotation, {0.0F, 0.0F, kBehindAll});
    }
    const float progress = MomentNow(*sim, *timeUp);
    // After the limit the Match may be on its next leg already, whose limit is not this sky's.
    if (!timeUp->since) shown->limitSeconds = LimitSecondsOf(*sim);
    if (shown->progress == progress) return {};
    // One whose shader or picture did not load is never complete: the box stays unseen, and the clear colour shows.
    if (!shown->progress && !view->Ready({sky->material}).complete) return {};
    const R::Material3d* material = view->Get(sky->material);
    if (material == nullptr) return {};
    auto on = drawn.GetMut<R::MeshMaterial3d>(kSkyBox);
    auto layers = drawn.GetMut<R::RenderLayers>(kSkyBox);
    if (!on || !layers) return {};
    if (!shown->progress) layers->mask = 1U << kWorldLayer;
    on->material = WithNumbers(*material, present::NumbersAt(sky->course, sky->afterLimit, progress, shown->limitSeconds));
    shown->progress = progress;
    return {};
}

K::SystemResult ShowCourseFog(K::Res<ClientSky> sky, K::Res<ClientView> sim, K::Res<TimeUp> timeUp, K::Local<ShownMoment> shown, K::Query<K::Read<R::DistanceFog>> fogged,
                              K::CommandsFor<K::Inserts<R::DistanceFog>, K::Removes<R::DistanceFog>> commands) {
    if (sky->course.empty()) return {};
    const float progress = MomentNow(*sim, *timeUp);
    if (shown->progress == progress) return {};
    shown->progress = progress;
    const std::optional<present::SkyFog> fog = present::FogOf(sky->fog, sky->afterLimit, progress);
    if (fog) {
        const auto byte = [](const float light) { return static_cast<std::uint8_t>(std::lround(Math::EncodeSrgb(light) * 255.0F)); };
        R::DistanceFog around;
        around.color = {byte(fog->color.x), byte(fog->color.y), byte(fog->color.z), 255};
        around.falloff = R::DistanceFog::ExponentialSquared{fog->density};
        commands.Insert(kCamera, around);
    } else if (fogged.Contains(kCamera)) {
        commands.Remove<R::DistanceFog>(kCamera);
    }
    return {};
}

} // namespace

float MomentNow(const ClientView& sim, const TimeUp& timeUp) noexcept {
    return timeUp.since ? 1.0F + timeUp.gone : present::CourseProgress(sim.tick, sim.startTick, sim.limitTick);
}

void PutSkyBox(K::World& world) {
    const T::Transform at{};
    world.Insert(kSkyBox, at);
    world.Insert(kSkyBox, T::GlobalTransform{T::ToMatrix(at)});
    R::Mesh3d box;
    box.model = BoxModel({2.0F, 2.0F, 2.0F}, {0.5F, 0.5F, 0.5F});
    world.Insert(kSkyBox, std::move(box));
    world.Insert(kSkyBox, R::MeshMaterial3d{});
    world.Insert(kSkyBox, R::RenderLayers{0});
    // Round the eye of whatever draws it, it would shade everything.
    world.Insert(kSkyBox, R::NotShadowCaster{});
}

void BuildSkyCourseView(GYO::Engine::Orchestration::WorldSetup& setup) {
    setup.Registrar().AddSystem<&ShowSkyBox>(InUpdate("object_fps_pvp.ShowSkyBox"));
    setup.Registrar().AddSystem<&ShowCourseFog>(InUpdate("object_fps_pvp.ShowCourseFog"));
}

} // namespace object_fps_pvp::client
