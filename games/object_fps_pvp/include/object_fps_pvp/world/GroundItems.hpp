#pragma once

// Items lying on the ground and a player picking them up (inventory-i2 declaration section 4). They are a player's
// ability, whatever placed the item (a scene's pickup point: world/Pickups.hpp; a later drop): RegisterGroundItems
// registers them in every World, with no condition. A player picks an item up through the interaction (E, the view,
// the item's reach): the authority takes OnGround off and inserts its ItemIn in one batch, or adds a stack's rounds to
// the stacks the player has, leaving what does not fit on the ground.
//
//   FixedUpdate/First      PoseGroundItems  both ends: an item on the ground gets its box, pose, Interactable and the
//                                           rules' ground item reach; one picked up loses them
//   FixedUpdate/PostUpdate PickUpItems      the authority, after JudgeInteractions: each Interacted at an item on the
//                                           ground, by the actor's ascending id; an item one actor took is not there
//                                           for the next

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace O = GYO::Engine::Orchestration;

// An item's box on the ground and its pose there (the box's centre half its height above the position, turned about +Y
// by the yaw, as a target's).
[[nodiscard]] GYO::Engine::Physics3d::Cuboid GroundBox(const GameRules& rules, const Item& item);
[[nodiscard]] GYO::Engine::Transform::Transform GroundPose(const GameRules& rules, const Item& item, const OnGround& lying);

// One item a holder has, as PlanPickup reads it: its entity, its slot, its item and its stack's count (none: it does
// not stack).
struct HeldEntry final {
    K::EntityId id = 0;
    std::uint32_t slot = 0;
    Item item;
    std::optional<std::uint32_t> count;
};

// Why an item stays on the ground: a weapon (an item that does not stack) has no free slot of its kinds; a stack fits
// in no stack of its own kind and no free slot.
enum class PickupRefusal : std::uint8_t { NoSlot = 0, NoRoom = 1 };

// What picking an item up does (the one rule, the authority's and the Client's prompt; inventory-i2 declaration 4.5):
//   - an item that does not stack goes whole into the first free slot (in the character's order) of a kind it goes in;
//   - a stack adds its rounds to the holder's stacks of the same item, in the slots' order, each up to the item's stack;
//     what is left goes whole into the first free slot of its kinds; what is left after that stays on the ground (the
//     same entity, its count the rest).
// refused: nothing moves. Otherwise: merges, the count each held stack gains; slot, the slot the item itself goes into
// (0: it does not); left, the count that stays on the ground (0: none stays, or it moved whole).
struct PickupPlan final {
    std::optional<PickupRefusal> refused;
    std::vector<std::pair<K::EntityId, std::uint32_t>> merges;
    std::uint32_t slot = 0;
    std::uint32_t left = 0;
};
[[nodiscard]] PickupPlan PlanPickup(const GameRules& rules, std::span<const HeldEntry> held, const Item& item,
                                    std::optional<std::uint32_t> count);

// The holder's items as PlanPickup reads them, through whatever reads them (a System's Queries, or a World): held gives
// HeldItems, items gives Item and ItemIn, stacks gives Stack (each a Get<T>(id)).
using PickupHeldQuery = K::Query<K::Read<HeldItems>>;
using PickupInQuery = K::Query<K::Read<Item>, K::Read<ItemIn>>;
template <class Held, class Items, class Stacks>
[[nodiscard]] std::vector<HeldEntry> HeldEntries(const Held& held, const Items& items, const Stacks& stacks, const K::EntityId holder) {
    std::vector<HeldEntry> entries;
    const HeldItems* list = held.template Get<HeldItems>(holder);
    if (list == nullptr) return entries;
    for (const K::EntityId id : *list) {
        const Item* item = items.template Get<Item>(id);
        const ItemIn* in = items.template Get<ItemIn>(id);
        if (item == nullptr || in == nullptr) continue;
        HeldEntry entry{id, in->slot, *item, std::nullopt};
        if (const Stack* stack = stacks.template Get<Stack>(id)) entry.count = stack->count;
        entries.push_back(entry);
    }
    return entries;
}

// The items on the ground and picking them up: PoseGroundItems and PickUpItems.
void RegisterGroundItems(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
