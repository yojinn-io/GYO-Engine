#pragma once

// A save's carried list taking items by the pickup's rule (world::PlanPickup: the stacks of the same item first, then
// the first free slot of its kinds), outside any World: what a merchant gives (client/Merchants.hpp) and what the
// stash gives back (client/Stash.hpp) go in this way, as an item picked up off the ground goes into a player's slots.

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

// Where an item went: the slots of the stacks it was added to, then the slot it took (by name); and how much of a
// stack did not go in (0: all of it did). Refused (PlanPickup's reason): none of it went in.
struct PlacedItem final {
    std::optional<world::PickupRefusal> refused;
    std::vector<std::string> slots;
    std::uint32_t left = 0;
};

// A carried list items are placed into one by one, each seeing the ones before it. An entry of the list whose item the
// rules do not know takes its slot (when the slot is the character's) and takes no stack; one whose slot the character
// does not have takes none. The list's entries stay as they are but for the stacks added to; an item that takes a slot
// is added at the end.
class CarriedPlacer final {
public:
    CarriedPlacer(const world::GameRules& rules, std::span<const world::CarriedItem> carried);

    // Places what of the item fits (its definition is one of the rules' items, its state one PlanInstance makes), what
    // is inside it (a container's) going with it into the slot it takes. Refused: the list is as it was.
    PlacedItem Place(const world::PickupContent& item, std::span<const world::CarriedItem> contents = {});

    [[nodiscard]] const std::vector<world::CarriedItem>& Carried() const noexcept { return carried_; }

private:
    [[nodiscard]] world::HeldEntry EntryOf(std::size_t at) const;

    const world::GameRules& rules_;
    std::vector<world::CarriedItem> carried_;
    // The list as PlanPickup reads it: an entry's id is its place in the list plus one.
    std::vector<world::HeldEntry> held_;
};

} // namespace object_fps_pvp::client
