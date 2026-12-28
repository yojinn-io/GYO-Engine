#include "client/CorpseView.hpp"

#include "object_fps_pvp/world/Components.hpp"

#include <algorithm>
#include <set>

namespace object_fps_pvp::client {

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

} // namespace object_fps_pvp::client
