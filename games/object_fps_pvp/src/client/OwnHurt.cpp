#include "client/OwnHurt.hpp"

#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include <cstdint>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;

namespace {

// The own player in the frame before: whether it was there and alive, and when it was last struck.
struct LastSeen final {
    bool alive = false;
    std::uint64_t hurtTick = 0;
};

// A first sight (it entered, or its connection came back) is no hurt, whenever it was struck before.
K::SystemResult FollowOwnHurt(K::Res<ClientView> view, K::Query<K::Read<PW::PlayerCombat>> combats, K::Local<LastSeen> last,
                              K::ResMut<OwnHurt> hurt) {
    const PW::PlayerCombat* combat = view->ownPlayer != 0 ? combats.Get<PW::PlayerCombat>(view->ownPlayer) : nullptr;
    const LastSeen seen = combat != nullptr ? LastSeen{combat->life == sim::LifeState::Alive, combat->hurtTick} : LastSeen{};
    hurt->now = last->alive && (!seen.alive || seen.hurtTick > last->hurtTick);
    *last = seen;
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
