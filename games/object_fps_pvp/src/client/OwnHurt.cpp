#include "client/OwnHurt.hpp"

#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;

namespace {

K::SystemResult FollowOwnHurt(K::Res<ClientView> view, K::Query<K::Read<PW::PlayerCombat>> combats, K::ResMut<OwnHurt> hurt) {
    const PW::PlayerCombat* combat = view->ownPlayer != 0 ? combats.Get<PW::PlayerCombat>(view->ownPlayer) : nullptr;
    const std::uint32_t hp = combat != nullptr ? combat->hp : 0;
    hurt->now = combat != nullptr && hp < hurt->hp;
    hurt->hp = hp;
    return {};
}

} // namespace

void BuildOwnHurt(O::WorldSetup& setup) {
    setup.Registrar().Resource<OwnHurt>({.name = "object_fps_pvp.OwnHurt"});
    setup.Registrar().AddSystem<&FollowOwnHurt>(InFrame("object_fps_pvp.FollowOwnHurt", O::DefaultSchedules::preUpdate));
    setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(OwnHurt{});
        return {};
    });
}

} // namespace object_fps_pvp::client
