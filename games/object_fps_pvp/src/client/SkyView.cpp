#include "client/SkyView.hpp"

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
    bool told = false;
};

// Nothing else says it: the loading screen counts a failed asset as done, and the clear colour looks like an arena
// without a sky.
K::SystemResult TellSkyFailure(K::Res<ClientSky> sky, K::Res<WA::AssetView> view, K::Local<ToldSkyFailure> state) {
    if (state->told) return {};
    const A::AssetLoadFailure* failure = view->Failure(sky->image);
    if (failure == nullptr) return {};
    state->told = true;
    Base::Log(Base::LogLevel::Warning, GYO_GAME_ID,
              "the sky " + std::string(sky->image.Id().Text()) + " did not load (" + Base::Describe(*failure) + "): the clear colour shows");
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
    ClientSky asked{world.Resource<WA::AssetRequests>()->Load<GYO::Engine::Image::ImageData>(A::AssetId(sky->image))};
    R::Skybox box;
    box.image = asked.image;
    if (sky->brightness) box.brightness = *sky->brightness;
    box.rotation = Math::MakeQuaternionFromAxisAngle({0, 1, 0}, Math::DegreesToRadians(sky->rotationDegrees));
    world.SetResource(std::move(asked));
    return box;
}

} // namespace object_fps_pvp::client
