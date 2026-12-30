#include "client/BadEffect.hpp"

#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;
namespace WT = GYO::Engine::WorldTime;

namespace {

// The own player's effects in the frame before (none: it was not seen).
using LastSeen = std::optional<std::vector<PW::BodyEffect>>;

bool Has(const std::vector<PW::BodyEffect>& list, const std::uint16_t effect) {
    return std::ranges::any_of(list, [&](const PW::BodyEffect& on) { return on.effect == effect; });
}

K::SystemResult FollowBadEffect(K::Res<ClientView> view, K::Res<PW::GameRules> rules, K::Res<WT::ActiveTime> time,
                                K::Query<K::Read<PW::BodyEffects>> bodies, K::Local<LastSeen> last, K::ResMut<BadEffect> bad) {
    const PW::BodyEffects* body = view->ownPlayer != 0 ? bodies.Get<PW::BodyEffects>(view->ownPlayer) : nullptr;
    const std::vector<PW::BodyEffect> none;
    const std::vector<PW::BodyEffect>& list = body != nullptr ? body->list : none;
    BadEffect& b = bad.Get();
    b.now = false;
    if (b.last && !Has(list, b.last->effect)) b.last.reset();
    if (last->has_value()) {
        for (const PW::BodyEffect& on : list) {
            if (Has(**last, on.effect) || on.effect >= rules->effects.size() || rules->effects[on.effect].good) continue;
            b.now = true;
            b.last = BadEffect::Got{on.effect, time->elapsed};
        }
    }
    *last = body != nullptr ? LastSeen(list) : std::nullopt;
    return {};
}

} // namespace

void BuildBadEffect(O::WorldSetup& setup) {
    setup.Registrar().Resource<BadEffect>({.name = "object_fps_pvp.BadEffect"});
    setup.Registrar().AddSystem<&FollowBadEffect>(InUpdate(std::string(FollowBadEffectSystem::kName)));
    setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(BadEffect{});
        return {};
    });
}

} // namespace object_fps_pvp::client
