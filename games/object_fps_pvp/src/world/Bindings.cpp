#include "object_fps_pvp/world/Bindings.hpp"

#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"

#include "engine/authority/Registrations.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <tuple>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;

void HashValue(K::Hasher& h, const BoundAct& v) {
    HashValue(h, v.target);
    HashValue(h, v.action);
}
void HashValue(K::Hasher& h, const Bindings& v) {
    HashValue(h, static_cast<std::uint64_t>(v.events.size()));
    for (const auto& [event, acts] : v.events) {
        HashValue(h, event);
        HashValue(h, acts);
    }
}

std::vector<BoundAct> ActsOf(const Bindings* bindings, const K::EntityId thing, const std::uint32_t event) {
    if (bindings != nullptr) {
        const auto written = std::ranges::find(bindings->events, event, &EventActs::event);
        if (written != bindings->events.end()) return written->acts;
    }
    if (event == kUsedEvent) return {BoundAct{thing, kFirstAction}};
    return {};
}

namespace {

// The players' uses first, by ascending actor, then what happened in the step before, as it was sent.
K::SystemResult RunBindings(K::MessageReader<Interacted> interacted, K::MessageReader<SceneEvent> happened, K::Query<K::Read<Bindings>> bindings,
                            K::MessageWriter<Act> acts) {
    std::set<std::tuple<K::EntityId, K::EntityId, std::uint32_t>> asked;
    const auto run = [&](const K::EntityId actor, const K::EntityId thing, const std::uint32_t event) {
        for (const BoundAct& act : ActsOf(bindings.Get<Bindings>(thing), thing, event)) {
            if (asked.emplace(actor, act.target, act.action).second) acts.Send(Act{actor, act.target, act.action});
        }
    };
    for (const Interacted* used : interacted.Read()) run(used->actor, used->target, kUsedEvent);
    for (const SceneEvent* one : happened.Read()) run(0, one->object, one->event);
    return {};
}

} // namespace

void RegisterBindings(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<Bindings>({.name = "Bindings"});
    A::AuthorityEntry(setup).Message<SceneEvent>("SceneEvent");
    A::AuthorityEntry(setup).Message<Act>("Act");
    r.AddSystem<&RunBindings>(FixedSystem(std::string(RunBindingsSystem::kName), std::string(O::DefaultSchedules::postUpdate), {JudgeInteractionsSystem{}}, Networked(setup)));
}

} // namespace object_fps_pvp::world
