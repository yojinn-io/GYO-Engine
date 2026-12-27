#pragma once

// What the Client shows of the corpses for a search (inventory-i4-corpse-search declaration 4.5): the Sim World's
// picture carries each corpse (CorpseSnapshot); the Frame World puts each on the entity of the same id (the character
// drawn lying there: PoseCharacters). What the interaction key does at one is its Container's to say (ActionFace.cpp).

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

} // namespace object_fps_pvp::client
