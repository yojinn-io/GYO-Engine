#pragma once

// A save's carried tree taking items by the pickup's rule (world::PlanPickup: the stacks of the same item first, then
// the first free place of its kinds -- the character's slots, then the containers it carries), outside any World: what
// a merchant gives (client/Merchants.hpp) and what the stash gives back (client/Stash.hpp) go in this way, as an item
// picked up off the ground goes into a player's slots and containers.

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
#include <string_view>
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

// What a move did: refused as a request of the World's is (the list as it was), or done: the slots it went to (as
// PlacedItem's; none: it was there already) and left, the count of a stack that stays where it was.
struct MovedItem final {
    std::optional<world::ItemRefusal> refused;
    std::vector<std::string> slots;
    std::uint32_t left = 0;
};

// Where an item put into one holder went: PlacedItem's, but for why it did not.
struct PlacedIn final {
    std::optional<world::PlaceProblem> problem;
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

    // Places the item whole, what is inside it with it, into one slot: the slot named slot of the holder at holder (the
    // indices that reach it from the top of the list; none: the character). No slot named: what the container at holder
    // takes of it, where world::TakenBy finds. A problem (world::CheckPlace's or TakenBy's, a holder not in the list being
    // NoSuchSlot): the list is as it was.
    PlacedIn PlaceIn(const world::PickupContent& item, std::span<const world::CarriedItem> contents, std::span<const std::size_t> holder,
                     std::optional<std::string_view> slot);

    // The item at item moved into the slot named slot of the holder at holder, as a request of the World's moves it
    // (world::PlanMove): whole into a free slot (at the end of its new list), a stack as much as fits onto one of its
    // kind, else the two change places. No slot named: into the container at holder where world::TakenBy finds, as a Stow
    // of the World's. No item there: Gone; no such holder: NoSuchSlot.
    MovedItem Move(std::span<const std::size_t> item, std::span<const std::size_t> holder, std::optional<std::string_view> slot);
    // The id in Tree of the item in the slot named slot of the holder at holder (none: 0).
    [[nodiscard]] GYO::Kernel::EntityId InSlot(std::span<const std::size_t> holder, std::string_view slot) const;

    [[nodiscard]] const std::vector<world::CarriedItem>& Carried() const noexcept { return carried_; }

    // The list as an item tree: each entry's id is its pre-order number plus one, the character (the root) kRoot; and
    // the indices that reach the entry of an id in the list (the root's: none).
    static constexpr GYO::Kernel::EntityId kRoot = std::numeric_limits<GYO::Kernel::EntityId>::max();
    [[nodiscard]] const world::ItemTree& Tree() const noexcept { return tree_; }
    [[nodiscard]] std::span<const std::size_t> PathOf(GYO::Kernel::EntityId id) const noexcept;

private:
    // An item given (in no list yet) put into the tree by a plan's effects: the slots it went to.
    std::vector<std::string> Put(const world::PickupContent& item, std::span<const world::CarriedItem> contents, std::span<const world::MoveEffect> effects);
    // The number a plan names an item given by: one none of the tree's items has.
    [[nodiscard]] GYO::Kernel::EntityId Given() const noexcept { return static_cast<GYO::Kernel::EntityId>(paths_.size() + 1); }
    // The tree read again (after a change).
    void Index();
    [[nodiscard]] world::CarriedItem& At(std::size_t id);
    // The list of what is directly in a holder (kRoot: the character's), and an item taken out of its list.
    [[nodiscard]] std::vector<world::CarriedItem>& ContentsOf(GYO::Kernel::EntityId holder);
    void Erase(GYO::Kernel::EntityId id);
    // The id of the holder at the indices (none: the character; not in the list: 0), and the number of its slot named
    // slot (it has none: 0); and back, the name of a holder's slot by its number.
    [[nodiscard]] GYO::Kernel::EntityId IdOf(std::span<const std::size_t> path) const;
    [[nodiscard]] std::uint32_t SlotOf(GYO::Kernel::EntityId holder, std::string_view slot) const;
    [[nodiscard]] std::string NameOf(GYO::Kernel::EntityId holder, std::uint32_t slot) const;

    const world::GameRules& rules_;
    std::vector<world::CarriedItem> carried_;
    world::ItemTree tree_;
    std::vector<std::vector<std::size_t>> paths_;
};

// Where an item of a carried tree is: the slots that reach it, from the character's down. Its id is its number in the list,
// another after a move; its place says which it is then.
using CarriedPlace = std::vector<std::uint32_t>;
[[nodiscard]] CarriedPlace CarriedPlaceOf(const world::ItemTree& tree, GYO::Kernel::EntityId item);

// The id in now of the item that had this id in was, after the item at from (none: one from outside the list) went into
// the slot at to (none: out of the list, or into what was there), what was there taking its place. 0: it is not in now
// (no item of its kind is where it should be).
[[nodiscard]] GYO::Kernel::EntityId Followed(const world::ItemTree& was, const world::ItemTree& now, GYO::Kernel::EntityId id,
                                             const std::optional<CarriedPlace>& from, const std::optional<CarriedPlace>& to);

} // namespace object_fps_pvp::client
