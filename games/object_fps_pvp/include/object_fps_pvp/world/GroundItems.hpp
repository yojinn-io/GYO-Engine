#pragma once

// Items lying on the ground, a player picking them up, and the moves of the items a player carries (inventory-i2
// declaration section 4; inventory-i4-move declaration 4.1). They are a player's ability, whatever placed the item (a
// scene's pickup point: world/Pickups.hpp; a drop): RegisterGroundItems registers them in every World, with no
// condition. A player picks an item up through the interaction (E, the view, the item's reach): the authority takes
// OnGround off and inserts its ItemIn in one batch, or adds a stack's rounds to the stacks the player has, leaving what
// does not fit on the ground. A player moves, splits and drops what it carries by requests (world/ItemRequests.hpp).
//
//   FixedUpdate/First      PoseGroundItems  both ends: an item on the ground gets its box, pose, Interactable and the
//                                           rules' ground item reach; one picked up loses them
//   FixedUpdate/PostUpdate MoveItems        the authority, in ItemMoveSet, after JudgeInteractions: each Interacted at an item on the
//                                           ground and each request waiting in the ledger's inbox, by the actor's
//                                           ascending id (its E first, then its requests as put); each move sees where
//                                           the step's earlier ones left the items

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace O = GYO::Engine::Orchestration;

// The Systems that move items at the authority (integration S11, inventory-i4-death declaration Q2 D): one set of the
// fixed schedule, after JudgeShots, ordered as a whole; one rule of where an item may go. Its members: LeaveCorpses (a
// death's items to a corpse: world/Corpses.hpp) before MoveItems (E and the requests). A new way an item moves at the
// authority joins it.
struct ItemMoveSet final : K::SetLabel {
    static constexpr std::string_view kName = "ItemMoveSet";
};

// An item's box on the ground and its pose there (the box's centre half its height above the position, turned about +Y
// by the yaw, as a target's).
[[nodiscard]] GYO::Engine::Physics3d::Cuboid GroundBox(const GameRules& rules, const Item& item);
[[nodiscard]] GYO::Engine::Transform::Transform GroundPose(const GameRules& rules, const Item& item, const OnGround& lying);

// One item a holder has, as PlanPickup reads it: its entity, its slot, its item, its stack's count (none: it does not
// stack) and what holds it: in, the container among the holder's items it is inside (0: the holder itself), whose
// slot list slot numbers (inventory-i4-move declaration 4.4).
struct HeldEntry final {
    K::EntityId id = 0;
    std::uint32_t slot = 0;
    Item item;
    std::optional<std::uint32_t> count;
    K::EntityId in = 0;
};

// A place an item can be put in: a slot (from 1) of the holder itself (in 0) or of a container among its items, the
// slot's kind, and how deep an item put there is (1: the holder's own slot; what is inside a container one deeper).
struct HeldPlace final {
    K::EntityId in = 0;
    std::uint32_t slot = 0;
    std::string_view kind;
    std::uint32_t depth = 1;
};

// The places of a holder in the one order items are put into them and taken from them (inventory-i4-move declaration
// 4.4; the user's Q1 B): the holder's own slots in their order; then its containers in pre-order -- at each level by
// slot, a container's own slots (in its container list's order) before the containers inside it. A container whose
// definition the rules do not know has no places; none deeper than kMaxCarriedDepth. The holder's own slots are the
// character's (a player); own gives another holder's (a container on the ground: its definition's container list).
[[nodiscard]] std::vector<HeldPlace> PlacesInOrder(const GameRules& rules, std::span<const HeldEntry> held);
[[nodiscard]] std::vector<HeldPlace> PlacesInOrder(const GameRules& rules, std::span<const HeldEntry> held,
                                                   std::span<const sim::EquipmentSlot> own);

// Why an item stays on the ground: a weapon (an item that does not stack) has no free slot of its kinds; a stack fits
// in no stack of its own kind and no free slot.
enum class PickupRefusal : std::uint8_t { NoSlot = 0, NoRoom = 1 };

// What picking an item up does (the one rule: the authority's pickup, the Client's prompt, a merchant's and the stash's
// placing into a save; inventory-i2 declaration 4.5, inventory-i4-move declaration 4.4), through the places in their
// order (PlacesInOrder):
//   - an item that does not stack goes whole into the first free place of a kind it goes in;
//   - a stack adds its rounds to the holder's stacks of the same item, in the places' order, each up to the item's
//     stack; what is left goes whole into the first free place of its kinds; what is left after that stays where it
//     was (the same entity, its count the rest).
// height: how deep the item's own tree goes (1: nothing inside it); a place it would go deeper than kMaxCarriedDepth
// from is not free for it. refused: nothing moves. Otherwise: merges, the count each held stack gains; into and slot,
// the place the item itself goes into (slot 0: it does not); left, the count that stays (0: none stays, or it moved
// whole).
struct PickupPlan final {
    std::optional<PickupRefusal> refused;
    std::vector<std::pair<K::EntityId, std::uint32_t>> merges;
    std::uint32_t slot = 0;
    std::uint32_t left = 0;
    K::EntityId into = 0;
};
[[nodiscard]] PickupPlan PlanPickup(const GameRules& rules, std::span<const HeldEntry> held, const Item& item,
                                    std::optional<std::uint32_t> count, std::uint32_t height = 1);

// The holder's items as PlanPickup reads them -- its own and, down its containers, what is inside them (each with the
// container it is in) -- through whatever reads them (a System's Queries, or a World): held gives HeldItems, items
// gives Item and ItemIn, stacks gives Stack (each a Get<T>(id)). No deeper than kMaxCarriedDepth.
using PickupHeldQuery = K::Query<K::Read<HeldItems>>;
using PickupInQuery = K::Query<K::Read<Item>, K::Read<ItemIn>>;
template <class Held, class Items, class Stacks>
[[nodiscard]] std::vector<HeldEntry> HeldEntries(const Held& held, const Items& items, const Stacks& stacks, const K::EntityId holder) {
    std::vector<HeldEntry> entries;
    const auto walk = [&](const auto& self, const K::EntityId at, const K::EntityId in, const std::uint32_t depth) -> void {
        const HeldItems* list = held.template Get<HeldItems>(at);
        if (list == nullptr || depth > kMaxCarriedDepth) return;
        for (const K::EntityId id : *list) {
            const Item* item = items.template Get<Item>(id);
            const ItemIn* place = items.template Get<ItemIn>(id);
            if (item == nullptr || place == nullptr) continue;
            HeldEntry entry{id, place->slot, *item, std::nullopt, in};
            if (const Stack* stack = stacks.template Get<Stack>(id)) entry.count = stack->count;
            entries.push_back(entry);
            self(self, id, id, depth + 1);
        }
    };
    walk(walk, holder, 0, 1);
    return entries;
}

// How deep an item's own tree goes (1: it holds nothing), down its HeldItems; no deeper than kMaxCarriedDepth + 1 (a
// tree that deep fits nowhere anyway).
template <class Held>
[[nodiscard]] std::uint32_t HeldHeight(const Held& held, const K::EntityId item, const std::uint32_t depth = 1) {
    std::uint32_t height = 1;
    const HeldItems* list = held.template Get<HeldItems>(item);
    if (list == nullptr || depth > kMaxCarriedDepth) return height;
    for (const K::EntityId inner : *list) height = std::max(height, 1 + HeldHeight(held, inner, depth + 1));
    return height;
}

// The items on the ground and their moves: PoseGroundItems, the item requests (RegisterItemRequests) and MoveItems.
void RegisterGroundItems(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
