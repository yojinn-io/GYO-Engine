#pragma once

// What the Client shows of the items on the ground (the pickups set; inventory-i2 declaration 4.10): the Sim World's
// picture carries them (GroundItemSnapshot); the Frame World puts each on the entity of the same id as a box in its
// item's look where it lies. What the interaction key does at one is GroundFace's to say.

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace object_fps_pvp::client {

// Frame World: on the entity of an item on the ground as shown.
struct ShownGroundItem final {
    static constexpr bool kInSummary = false;
};

// Of the Sim (or Solo) World, for its picture: every item with OnGround, by ascending id.
[[nodiscard]] std::vector<GroundItemSnapshot> GroundItemsOf(K::World& world);
// An item on the ground's answer to FaceOf: the key picks it up, or it does not fit (PlanPickup: the Match's rule); at a
// container tapped it searches and opens it, held it picks it up when it fits, whether it is being searched or not. Its
// name and count are the info.
[[nodiscard]] std::optional<ActionFace> GroundFace(K::World& world, K::EntityId id, std::uint32_t action);

// Frame World, the exchange in: each item of the picture on the entity of its id, drawn in its item's look (an item with
// none among looks: mid grey); an item no longer in it goes.
void ApplyGroundItems(K::World& world, const WorldSnapshot& snapshot, const std::vector<sim::ItemLook>& looks);

// Frame World: the types (in every screen, with the other Frame types).
void RegisterGroundViewTypes(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
