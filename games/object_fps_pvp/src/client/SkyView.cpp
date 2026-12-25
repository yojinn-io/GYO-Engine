#include "client/SkyView.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/world_asset/AssetRequests.hpp"

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace WA = GYO::Engine::WorldAsset;

void RegisterSkyTypes(GYO::Engine::Orchestration::WorldSetup& setup) {
    setup.Registrar().Resource<ClientSky>({.name = "object_fps_pvp.ClientSky"});
}

std::optional<R::Skybox> PrepareSky(GYO::Kernel::World& world, const sim::ArenaContent& arena, const present::SkySettings& skies) {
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
