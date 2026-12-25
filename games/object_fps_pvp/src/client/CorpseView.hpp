#pragma once

// What the Client shows of the corpses for a search (inventory-i4-corpse-search declaration 4.5): the Sim World's
// picture carries each corpse (CorpseSnapshot); the Frame World puts each on the entity of the same id (the character
// drawn lying there: PoseCharacters), and PromptCorpses writes the focus card when the focus is one: the interaction key
// searches it and opens the inventory at it (InventoryScreen.cpp OpenInventory).

#include "client/ClientExchange.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <vector>

namespace object_fps_pvp::client {

// Of the Sim (or Solo) World, for its picture: every entity with a Corpse, by ascending id.
[[nodiscard]] std::vector<CorpseSnapshot> CorpsesOf(K::World& world);

// Frame World, the exchange in: each corpse of the picture on the entity of its id (its Corpse, written only when it
// changed); one no longer in it goes.
void ApplyCorpses(K::World& world, const WorldSnapshot& snapshot);

// Frame World: the prompt's System (the game screen).
void BuildCorpseView(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
