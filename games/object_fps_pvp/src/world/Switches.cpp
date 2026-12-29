#include "object_fps_pvp/world/Switches.hpp"

#include "object_fps_pvp/world/Bindings.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"

#include <map>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace N = GYO::Engine::Net;

void HashValue(K::Hasher& h, const SwitchState& v) { HashValue(h, v.on); }
void HashValue(K::Hasher& h, const SwitchLight& v) {
    HashValue(h, v.on.x);
    HashValue(h, v.on.y);
    HashValue(h, v.on.z);
}

namespace {

N::Codec<SwitchState> SwitchStateCodec() {
    return {[](N::NetWriter& w, const SwitchState& v) { w.Value(v.on); },
            [](N::NetReader& r, SwitchState& v) { return r.Value(v.on) && v.on <= 1; }, 1};
}

bool After(const SwitchAction action, const bool on) {
    switch (action) {
    case SwitchAction::Toggle: return !on;
    case SwitchAction::TurnOn: return true;
    case SwitchAction::TurnOff: return false;
    }
    return on;
}

// A switch's Acts in their order, then its event once: two players at one switch in one step leave it as it was, and
// nothing has happened to it.
K::SystemResult OperateSwitches(K::MessageReader<Act> acts, K::Query<K::Write<SwitchState>> switches, K::MessageWriter<SceneEvent> events) {
    std::map<K::EntityId, bool> turned;
    for (const Act* act : acts.Read()) {
        const SwitchState* state = switches.Get<SwitchState>(act->target);
        if (state == nullptr) continue;
        bool& on = turned.try_emplace(act->target, state->on != 0).first->second;
        on = After(static_cast<SwitchAction>(act->action), on);
    }
    for (const auto& [id, on] : turned) {
        auto state = switches.GetMut<SwitchState>(id);
        if ((state.Read().on != 0) == on) continue;
        state->on = on ? 1 : 0;
        events.Send(SceneEvent{id, static_cast<std::uint32_t>(on ? SwitchEvent::TurnedOn : SwitchEvent::TurnedOff)});
    }
    return {};
}

} // namespace

void RegisterSwitches(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<SwitchLight>({.name = "SwitchLight"});
    A::AuthorityEntry(setup).Component<SwitchState>("SwitchState");
    if (Networked(setup)) N::NetEntry(setup).Replicate<SwitchState>("SwitchState", SwitchStateCodec());
    r.AddSystem<&OperateSwitches>(FixedSystem("OperateSwitches", std::string(O::DefaultSchedules::postUpdate), {RunBindingsSystem{}}, Networked(setup)));
}

} // namespace object_fps_pvp::world
