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

// Frame World, Main/Update, in FocusPromptSet: when the focus is a corpse, what the interaction key would do
// (WriteSearchCard).
K::SystemResult PromptCorpses(K::Query<K::Read<ShownCorpse>> shown, K::Res<InterfaceLines> lines, K::ResMut<FocusCard> card) {
    if (!card.Read().target) return {};
    const ShownCorpse* corpse = shown.Get<ShownCorpse>(*card.Read().target);
    if (corpse != nullptr) WriteSearchCard(card, lines->lines, corpse->searching);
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

void BuildCorpseView(O::WorldSetup& setup) { setup.Registrar().AddSystem<&PromptCorpses>(FocusPrompt("object_fps_pvp.PromptCorpses")); }

} // namespace object_fps_pvp::client
