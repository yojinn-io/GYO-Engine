#include "client/WornSave.hpp"

#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/WearItems.hpp"

#include <utility>

namespace object_fps_pvp::client {

namespace {

namespace K = GYO::Kernel;
namespace PW = object_fps_pvp::world;
namespace WT = GYO::Engine::WorldTime;

// What the exchange asked to send, and the count sent (as SimHandIn).
struct WornSends final {
    static constexpr bool kInSummary = false;
    PW::WearCarried asked;
    std::uint64_t askedSends = 0;
    std::uint64_t sent = 0;
};

// Frame World: nothing of the save is said to a Match before the content check, as the hand-in (a single player's World
// has no other end to check against). A save that does not read: the
// player wears nothing (the stash's page says why it does not read), and the game goes on.
K::SystemResult SayWornSave(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<PW::GameRules> rules, K::Res<WT::RealTime> real,
                            K::ResMut<WornSave> worn) {
    if (!origin->wearsCarried || !sim->connected || (origin->screen == Screen::MultiGame && !sim->mismatch.same)) return {};
    if (!worn.Read().read) {
        worn->read = true;
        auto save = ReadSave(origin->savePath);
        if (save) {
            WearWritten(*origin, worn.Get(), save->carried);
        } else {
            LogSaveFailure("the items worn", save.error());
        }
    }
    const WornSave& now = worn.Read();
    if (!now.list) return {};
    const bool resend = sim->ownPlayer != 0 && real->elapsed - now.lastSent >= WT::Nanoseconds(origin->handIn.resend * 1e9) &&
                        PW::WornList(*rules, origin->user, *now.list) != sim->carried;
    if (!now.changed && !resend) return {};
    worn->changed = false;
    worn->lastSent = real->elapsed;
    ++worn->sends;
    return {};
}

K::SystemResult SendWornList(K::ResMut<WornSends> sends, K::MessageWriter<PW::WearCarried> messages) {
    if (sends.Read().askedSends == sends.Read().sent) return {};
    messages.Send(sends.Read().asked);
    sends->sent = sends.Read().askedSends;
    return {};
}

} // namespace

void WearWritten(const GameOrigin& origin, WornSave& worn, const std::vector<PW::CarriedItem>& carried) {
    if (!origin.wearsCarried) return;
    worn.list = carried;
    worn.changed = true;
}

void BuildWornSave(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<WornSave>({.name = "object_fps_pvp.WornSave"});
    r.AddSystem<&SayWornSave>(InUpdate("object_fps_pvp.SayWornSave"));
    setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(WornSave{});
        return {};
    });
}

void AskWornSave(ClientExchange& exchange, const K::World& world) {
    const WornSave& worn = *world.Resource<WornSave>();
    if (worn.sends != 0) exchange.AskWear(*worn.list, worn.sends);
}

void BuildWornSends(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<WornSends>({.name = "object_fps_pvp.WornSends"});
    r.AddSystem<&SendWornList>(InUpdate("object_fps_pvp.SendWornList"));
    setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(WornSends{});
        return {};
    });
}

void TakeWornSave(ClientExchange& exchange, K::World& world) {
    auto asked = exchange.TakeWear(world.Resource<WornSends>()->askedSends);
    if (!asked) return;
    WornSends& sends = *world.ResourceMut<WornSends>();
    sends.asked.items = std::move(asked->first);
    sends.askedSends = asked->second;
}

} // namespace object_fps_pvp::client
