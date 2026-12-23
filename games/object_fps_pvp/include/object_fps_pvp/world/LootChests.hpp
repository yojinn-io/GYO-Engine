#pragma once

// What fills the loot chests (loot-tables declaration 2.4). A chest is a scene fixture (world/Fixtures.hpp LootChest) that
// is searched where it stands (world/Search.hpp). The authority rolls each chest's table once, in the World's first
// step, and puts what it gives into the chest's slots, from the first: items held by the chest as any holder holds them,
// so finding, taking and putting back are the search's and MoveItems' own. Nothing fills a chest again (the user's Q1 A).
// Rolled then and not when a chest is first opened: the roll is the same, and a search never waits for its holder's items.
//
//   FixedUpdate/Update     FillChests     the authority: every chest not filled yet

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;

// Whether a chest was filled (the authority's; a Client's stays as put, and nothing sends it).
struct ChestFilled final {
    bool filled = false;
    friend bool operator==(const ChestFilled&, const ChestFilled&) = default;
};
void HashValue(K::Hasher&, const ChestFilled&);

// Registers LootChest, ChestFilled and FillChests.
void RegisterLootChests(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
