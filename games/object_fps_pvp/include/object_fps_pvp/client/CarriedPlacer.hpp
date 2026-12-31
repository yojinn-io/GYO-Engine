#pragma once

// A carried tree taking items by the pickup's rule (world::PlanPickup: the stacks of the same item first, then
// the first free place of its kinds -- the character's slots, then the containers it carries), outside any World: what
// a merchant's offer would make of it (client/Merchants.hpp), as an item picked up off the ground goes into a player's
// slots and containers.

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

// Where an item went: the slots of the stacks it was added to, then the slot it took (by name: the character's, or the
// container's it went into); and how much of a stack did not go in (0: all of it did). Refused (PlanPickup's reason):
// none of it went in.
struct PlacedItem final {
    std::optional<world::PickupRefusal> refused;
    std::vector<std::string> slots;
    std::uint32_t left = 0;
};

// A carried tree items are placed into one by one, each seeing the ones before it. An entry whose item the rules do not
// know takes its slot (when its holder has the slot) and takes no stack and holds no place; one whose slot its holder
// (the character, or the container it is inside) does not have takes none. The entries stay as they are but for the
// stacks added to; an item that takes a slot is added at the end of its holder's list (the character's, or the
// container's contents).
class CarriedPlacer final {
public:
    CarriedPlacer(const world::GameRules& rules, std::span<const world::CarriedItem> carried);

    // Places what of the item fits (its definition is one of the rules' items, its state one PlanInstance makes), what
    // is inside it (a container's) going with it into the slot it takes. Refused: the list is as it was.
    PlacedItem Place(const world::PickupContent& item, std::span<const world::CarriedItem> contents = {});

    [[nodiscard]] const std::vector<world::CarriedItem>& Carried() const noexcept { return carried_; }

private:
    // The character's id in the tree; an entry's is its pre-order number plus one.
    static constexpr GYO::Kernel::EntityId kRoot = std::numeric_limits<GYO::Kernel::EntityId>::max();

    // An item given (in no list yet) put into the tree by a plan's effects: the slots it went to.
    std::vector<std::string> Put(const world::PickupContent& item, std::span<const world::CarriedItem> contents, std::span<const world::MoveEffect> effects);
    // The number a plan names an item given by: one none of the tree's items has.
    [[nodiscard]] GYO::Kernel::EntityId Given() const noexcept { return static_cast<GYO::Kernel::EntityId>(paths_.size() + 1); }
    // The tree read again (after a change).
    void Index();
    [[nodiscard]] world::CarriedItem& At(std::size_t id);
    // The list of what is directly in a holder (kRoot: the character's).
    [[nodiscard]] std::vector<world::CarriedItem>& ContentsOf(GYO::Kernel::EntityId holder);
    // The name of a holder's slot by its number.
    [[nodiscard]] std::string NameOf(GYO::Kernel::EntityId holder, std::uint32_t slot) const;

    const world::GameRules& rules_;
    std::vector<world::CarriedItem> carried_;
    world::ItemTree tree_;
    std::vector<std::vector<std::size_t>> paths_;
};

} // namespace object_fps_pvp::client
