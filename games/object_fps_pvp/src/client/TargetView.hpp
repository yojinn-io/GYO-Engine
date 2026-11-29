#pragma once

// What the Client shows of the targets set (overhead-ui declaration 3.5, as the doors, interact-door declaration
// section 8): the Sim World's picture carries the targets (TargetSnapshot); the Frame World puts each on the entity of
// the same id, with its box drawn where it stands (darker while broken), and its state while the Match sends it. The
// label over it is TagTargetOverheads' (ClientWorld.cpp).

#include "client/ClientExchange.hpp"

#include "engine/kernel/Kernel.hpp"

#include <vector>

namespace object_fps_pvp::client {

// Of the Sim (or Solo) World, for its picture: every entity with a TargetShape, by ascending id, its state only while
// the Match sends it (a World with net is told what it is not sending: net's NotReceiving).
[[nodiscard]] std::vector<TargetSnapshot> TargetsOf(K::World& world);

// Frame World, the exchange in: each target of the picture on the entity of its id (its shape, its picture, its state
// or none); a target no longer in the picture goes.
void ApplyTargets(K::World& world, const WorldSnapshot& snapshot);

} // namespace object_fps_pvp::client
