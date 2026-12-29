#include "object_fps_pvp/world/OnOff.hpp"

#include "object_fps_pvp/world/GameSystems.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"

#include <cstddef>
#include <map>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace N = GYO::Engine::Net;

void HashValue(K::Hasher& h, const OnOffState& v) { HashValue(h, v.on); }
void HashValue(K::Hasher& h, const OnOffWanted& v) { HashValue(h, v.on); }
void HashValue(K::Hasher& h, const OnOffFollows& v) { HashValue(h, v.thing); }
void HashValue(K::Hasher& h, const OnOffHeld& v) { HashValue(h, v.held); }

void PutOnOff(K::World& world, const K::EntityId thing, const OnOffStart& start) {
    world.Insert(thing, OnOffState{static_cast<std::uint8_t>(start.on ? 1 : 0)});
    if (start.follows != 0) {
        world.Insert(thing, OnOffFollows{start.follows});
    } else {
        world.Insert(thing, OnOffWanted{start.on});
    }
}

namespace {

N::Codec<OnOffState> OnOffStateCodec() {
    return {[](N::NetWriter& w, const OnOffState& v) { w.Value(v.on); },
            [](N::NetReader& r, OnOffState& v) { return r.Value(v.on) && v.on <= 1; }, 1};
}

// What the step's Acts at one thing come to.
struct Asked final {
    bool on = false;
    // By more than toggles: it holds though the thing is so already (it may be what ends a wait).
    bool outright = false;
    // The place of the last of them among the step's Acts.
    std::size_t last = 0;
};

K::SystemResult SettleOnOff(K::MessageReader<Act> acts, K::Query<K::Write<OnOffState>> things, K::Query<K::Write<OnOffWanted>> wanted,
                            K::Query<K::Read<OnOffFollows>> follows, K::Query<K::Read<OnOffHeld>> held, K::MessageWriter<SceneEvent> events) {
    const auto followed = [&](const K::EntityId thing) {
        const OnOffFollows* other = follows.Get<OnOffFollows>(thing);
        return other != nullptr ? other->thing : thing;
    };
    const auto isHeld = [&](const K::EntityId thing) {
        const OnOffHeld* back = held.Get<OnOffHeld>(thing);
        return back != nullptr && back->held;
    };
    // Each thing's own Acts in their order: two players at one switch in one step leave it as it was. Two at two switches
    // of one door both see them off, and both ask for on.
    std::map<K::EntityId, Asked> asked;
    std::size_t place = 0;
    for (const Act* act : acts.Read()) {
        ++place;
        const OnOffState* state = things.Get<OnOffState>(act->target);
        if (state == nullptr || !OnAfter(act->action, state->on != 0)) continue;
        const bool toggles = act->action == static_cast<std::uint32_t>(OnOffAction::Toggle);
        // A hand at a door that cannot turn does nothing: neither is it kept, nor does it undo what the door waits for.
        if (toggles && isHeld(act->target)) continue;
        Asked& one = asked.try_emplace(act->target, Asked{.on = state->on != 0}).first->second;
        one.on = *OnAfter(act->action, one.on);
        one.outright = one.outright || !toggles;
        one.last = place;
    }
    // What was asked last holds, whichever of the things it was asked of.
    std::map<std::size_t, std::pair<K::EntityId, bool>> inOrder;
    for (const auto& [thing, one] : asked) {
        if (one.outright || one.on != (things.Get<OnOffState>(thing)->on != 0)) inOrder.emplace(one.last, std::pair(followed(thing), one.on));
    }
    for (const auto& [at, asks] : inOrder) wanted.GetMut<OnOffWanted>(asks.first)->on = asks.second;
    things.ForEach([&](const K::EntityId thing, K::Mut<OnOffState> state) {
        const bool on = wanted.Get<OnOffWanted>(followed(thing))->on;
        if ((state.Read().on != 0) == on || isHeld(thing)) return;
        state->on = on ? 1 : 0;
        events.Send(SceneEvent{thing, static_cast<std::uint32_t>(on ? OnOffEvent::TurnedOn : OnOffEvent::TurnedOff)});
    });
    return {};
}

} // namespace

void RegisterOnOff(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<OnOffWanted>({.name = "OnOffWanted"});
    r.Component<OnOffFollows>({.name = "OnOffFollows"});
    r.Component<OnOffHeld>({.name = "OnOffHeld"});
    A::AuthorityEntry(setup).Component<OnOffState>("OnOffState");
    if (Networked(setup)) N::NetEntry(setup).Replicate<OnOffState>("OnOffState", OnOffStateCodec());
    r.AddSystem<&SettleOnOff>(FixedSystem(std::string(SettleOnOffSystem::kName), std::string(O::DefaultSchedules::postUpdate), {RunBindingsSystem{}}, Networked(setup)));
}

} // namespace object_fps_pvp::world
