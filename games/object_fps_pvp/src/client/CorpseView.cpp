#include "client/CorpseView.hpp"

#include "client/GroundView.hpp"
#include "client/InteractionView.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include <algorithm>
#include <set>
#include <string>

namespace object_fps_pvp::client {

namespace {

// Frame World, Main/Update, before ShowFocusCard: when the focus is a corpse, what the interaction key would do
// (world::InteractKindOf: search it; the corpse the own player searches: nothing, and the card says it is being searched).
// No info line: what a corpse's would say is not decided (declaration 4.5).
K::SystemResult PromptCorpses(K::Query<K::Read<ShownCorpse>> shown, K::Res<InterfaceLines> lines, K::ResMut<FocusCard> card) {
    if (!card.Read().target) return {};
    const ShownCorpse* corpse = shown.Get<ShownCorpse>(*card.Read().target);
    if (corpse == nullptr) return {};
    const std::string key(kInteractKey.name);
    const std::optional<std::string> action = corpse->searching ? present::Say(lines->lines, present::UiLine::Searching, {})
                                                                : present::Say(lines->lines, present::UiLine::Search, {{"key", key}});
    // Without its action's line the card says nothing (focus-card declaration 3.3: a line not written does not show).
    WriteCard(card, action.value_or(std::string{}), {});
    return {};
}

} // namespace

std::vector<CorpseSnapshot> CorpsesOf(K::World& world) {
    std::vector<CorpseSnapshot> corpses;
    if (!world.Types().ComponentIdOf<PW::Corpse>()) return corpses;
    const K::EntityId own = PW::OwnPlayer(world);
    const PW::Searching* searching = own != 0 ? world.Get<PW::Searching>(own) : nullptr;
    for (const K::EntityId id : world.Keys<PW::Corpse>()) {
        corpses.push_back(CorpseSnapshot{id, *world.Get<PW::Corpse>(id), searching != nullptr && searching->holder == id});
    }
    std::sort(corpses.begin(), corpses.end(), [](const CorpseSnapshot& a, const CorpseSnapshot& b) { return a.id < b.id; });
    return corpses;
}

void ApplyCorpses(K::World& world, const WorldSnapshot& snapshot) {
    std::set<K::EntityId> pictured;
    for (const CorpseSnapshot& corpse : snapshot.corpses) {
        pictured.insert(corpse.id);
        if (const PW::Corpse* had = world.Get<PW::Corpse>(corpse.id); had == nullptr || !(*had == corpse.corpse)) world.Insert(corpse.id, corpse.corpse);
        const ShownCorpse now{corpse.searching};
        if (const ShownCorpse* had = world.Get<ShownCorpse>(corpse.id); had == nullptr || !(*had == now)) world.Insert(corpse.id, now);
    }
    std::vector<K::EntityId> gone;
    for (const K::EntityId id : world.Keys<PW::Corpse>()) {
        if (!pictured.contains(id)) gone.push_back(id);
    }
    for (const K::EntityId id : gone) world.Despawn(id);
}

void RegisterCorpseViewTypes(O::WorldSetup& setup) { setup.Registrar().Component<ShownCorpse>({.name = "object_fps_pvp.ShownCorpse"}); }

void BuildCorpseView(O::WorldSetup& setup) {
    K::SystemOptions options;
    options.name = std::string(PromptCorpsesSystem::kName);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    // After the items' prompt: the focus is one target, so at most one of them writes.
    mount.after = {PromptPickupsSystem{}};
    options.mounts.push_back(std::move(mount));
    setup.Registrar().AddSystem<&PromptCorpses>(std::move(options));
}

} // namespace object_fps_pvp::client
