#include "client/CorpseView.hpp"

#include "client/GroundView.hpp"
#include "client/InteractionView.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"

#include <algorithm>
#include <set>
#include <string>

namespace object_fps_pvp::client {

namespace {

// Frame World, Main/Update, in FocusPromptSet: when the focus is a corpse, what the interaction key does (searches it and
// opens the inventory at it: OpenInventory; nothing where a search may not be done). While it is searched too: the key opens
// the inventory again.
// No info line: what a corpse's would say is not decided (inventory-i4-corpse-search declaration 4.5).
K::SystemResult PromptCorpses(K::Query<K::Read<PW::Corpse>> corpses, K::Res<PW::GameRules> rules, K::Res<ClientView> view, K::Res<InterfaceLines> lines,
                              K::ResMut<FocusCard> card) {
    if (!card.Read().target || !corpses.Contains(*card.Read().target)) return {};
    if (PW::JudgeAction({.action = PW::PlayerAction::Search, .rules = *rules, .playing = view->begun, .alive = true})) return {};
    // Without its action's line the card says nothing (focus-card declaration 3.3: a line not written does not show).
    WriteCard(card, present::Say(lines->lines, present::UiLine::Search, {{"key", std::string(kInteractKey.name)}}).value_or(std::string()), {});
    return {};
}

} // namespace

std::vector<CorpseSnapshot> CorpsesOf(K::World& world) {
    std::vector<CorpseSnapshot> corpses;
    if (!world.Types().ComponentIdOf<PW::Corpse>()) return corpses;
    for (const K::EntityId id : world.Keys<PW::Corpse>()) {
        corpses.push_back(CorpseSnapshot{id, *world.Get<PW::Corpse>(id)});
    }
    std::sort(corpses.begin(), corpses.end(), [](const CorpseSnapshot& a, const CorpseSnapshot& b) { return a.id < b.id; });
    return corpses;
}

void ApplyCorpses(K::World& world, const WorldSnapshot& snapshot) {
    std::set<K::EntityId> pictured;
    for (const CorpseSnapshot& corpse : snapshot.corpses) {
        pictured.insert(corpse.id);
        if (const PW::Corpse* had = world.Get<PW::Corpse>(corpse.id); had == nullptr || !(*had == corpse.corpse)) world.Insert(corpse.id, corpse.corpse);
    }
    std::vector<K::EntityId> gone;
    for (const K::EntityId id : world.Keys<PW::Corpse>()) {
        if (!pictured.contains(id)) gone.push_back(id);
    }
    for (const K::EntityId id : gone) world.Despawn(id);
}

void BuildCorpseView(O::WorldSetup& setup) { setup.Registrar().AddSystem<&PromptCorpses>(FocusPrompt("object_fps_pvp.PromptCorpses")); }

} // namespace object_fps_pvp::client
