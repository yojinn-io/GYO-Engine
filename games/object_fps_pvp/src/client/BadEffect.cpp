#include "client/BadEffect.hpp"

#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;
namespace WT = GYO::Engine::WorldTime;

namespace {

// The own player as it was seen before (none: it was not).
struct Seen final {
    std::vector<PW::BodyEffect> list;                // in the frame before
    std::map<std::uint16_t, std::uint64_t> started;  // of each effect it has had, when it last began
};
using LastSeen = std::optional<Seen>;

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
    if (body == nullptr) {
        last->reset();
        return {};
    }
    const bool first = !last->has_value();
    if (first) last->emplace();
    Seen& seen = **last;
    for (const PW::BodyEffect& on : list) {
        // One this Client had ended ahead of the Match, which gave it more time before its end, comes back as it began.
        const auto [began, unknown] = seen.started.try_emplace(on.effect, on.startTick);
        const bool back = !unknown && began->second == on.startTick;
        began->second = on.startTick;
        if (first || back || Has(seen.list, on.effect) || on.effect >= rules->effects.size() || rules->effects[on.effect].good) continue;
        b.now = true;
        b.last = BadEffect::Got{on.effect, time->elapsed};
    }
    seen.list = list;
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
