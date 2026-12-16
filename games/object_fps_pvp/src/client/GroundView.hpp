#pragma once

// What the Client shows of the items on the ground (the pickups set; inventory-i2 declaration 4.10): the Sim World's
// picture carries them (GroundItemSnapshot, with whether the own player could pick each up now); the Frame World puts
// each on the entity of the same id as a box in its item's look where it lies, and PromptPickups writes the focus card
// when the focus is one: what the interaction key would do, and the item's name and count.

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// Frame World: an item on the ground as shown (its name, count and whether it fits, for the prompt).
struct ShownGroundItem final {
    static constexpr bool kInSummary = false;
    std::string name;
    std::optional<std::uint32_t> count;
    bool fits = false;
    bool search = false;
};

// Of the Sim (or Solo) World: the own player (the LocalUser's; 0: none).
[[nodiscard]] K::EntityId OwnPlayerOf(K::World& world);

// Of the Sim (or Solo) World, for its picture: every item with OnGround, by ascending id.
[[nodiscard]] std::vector<GroundItemSnapshot> GroundItemsOf(K::World& world);

// Frame World, the exchange in: each item of the picture on the entity of its id, drawn in its item's look (an item with
// none among looks: mid grey); an item no longer in it goes.
void ApplyGroundItems(K::World& world, const WorldSnapshot& snapshot, const std::vector<sim::ItemLook>& looks);

// Frame World: the types (in every screen, with the other Frame types) and the prompt's System (the game screen).
void RegisterGroundViewTypes(O::WorldSetup& setup);
void BuildGroundView(O::WorldSetup& setup);

// PromptPickups as an order target (ShowHud runs after it).
struct PromptPickupsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PromptPickups";
};

} // namespace object_fps_pvp::client
