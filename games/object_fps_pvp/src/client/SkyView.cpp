#include "client/SkyView.hpp"

#include "client/SkyCourseView.hpp"
#include "client/SystemMounts.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/base/Log.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <string>
#include <utility>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace WA = GYO::Engine::WorldAsset;

namespace {

struct ToldSkyFailure final {
    bool looked = false;
};

// Why the sky did not load, of a group that has finished with a failure. A material is there without its shader or its
// picture, and draws nothing.
std::string WhyNot(const ClientSky& sky, const WA::AssetView& view, const WA::AssetReadiness& ready) {
    const A::AssetLoadFailure* own = sky.course.empty() ? view.Failure(sky.image) : view.Failure(sky.material);
    return own != nullptr ? Base::Describe(*own) : "its " + std::string(ready.failures.front().id.Text()) + " did not";
}

// Once, when the sky has finished loading. Nothing else says it: the loading screen counts a failed asset as done, and the
// clear colour looks like an arena without a sky.
K::SystemResult TellSkyFailure(K::Res<ClientSky> sky, K::Res<WA::AssetView> view, K::Local<ToldSkyFailure> state) {
    if (state->looked) return {};
    const WA::UntypedHandle asked = sky->course.empty() ? WA::UntypedHandle(sky->image) : WA::UntypedHandle(sky->material);
    if (asked.Id().Empty()) return {};
    const WA::AssetReadiness ready = view->Ready({asked});
    if (!ready.allFinished || !ready.dependenciesFinished) return {};
    state->looked = true;
    if (ready.failures.empty()) return {};
    Base::Log(Base::LogLevel::Warning, GYO_GAME_ID,
              "the sky " + std::string(asked.Id().Text()) + " did not load (" + WhyNot(*sky, *view, ready) + "): the clear colour shows");
    return {};
}

} // namespace

void RegisterSkyTypes(GYO::Engine::Orchestration::WorldSetup& setup) {
    setup.Registrar().Resource<ClientSky>({.name = "object_fps_pvp.ClientSky"});
}

void BuildSkyView(GYO::Engine::Orchestration::WorldSetup& setup) {
    setup.Registrar().AddSystem<&TellSkyFailure>(InUpdate("object_fps_pvp.TellSkyFailure"));
}

std::optional<R::Skybox> PrepareSky(K::World& world, const sim::ArenaContent& arena, const present::SkySettings& skies) {
    const present::Sky* sky = present::SkyOf(arena, skies);
    if (sky == nullptr) {
        world.SetResource(ClientSky{});
        return std::nullopt;
    }
    const WA::AssetRequests& requests = *world.Resource<WA::AssetRequests>();
    ClientSky asked;
    if (!sky->timeUpShow.empty()) asked.timeUpShow = requests.Load<GYO::Engine::Timeline::Timeline>(A::AssetId(sky->timeUpShow));
    if (!sky->course.empty()) {
        asked.material = requests.Load<R::Material3d>(A::AssetId(sky->material));
        asked.course = sky->course;
        asked.fog = sky->fog;
        asked.afterLimit = sky->afterLimit;
        world.SetResource(std::move(asked));
        PutSkyBox(world);
        return std::nullopt;
    }
    asked.image = requests.Load<GYO::Engine::Image::ImageData>(A::AssetId(sky->image));
    R::Skybox box;
    box.image = asked.image;
    if (sky->brightness) box.brightness = *sky->brightness;
    box.rotation = Math::MakeQuaternionFromAxisAngle({0, 1, 0}, Math::DegreesToRadians(sky->rotationDegrees));
    world.SetResource(std::move(asked));
    return box;
}

} // namespace object_fps_pvp::client
