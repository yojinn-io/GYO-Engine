#pragma once

// The item rules as pure plans over a holder's tree (world/ItemTree.hpp): what picking an item up does. The authority
// carries a plan out (MoveItems); a Client's prompt, a merchant and the stash read the same plan.

#include "object_fps_pvp/world/ItemTree.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

// Why an item stays on the ground: a weapon (an item that does not stack) has no free slot of its kinds; a stack fits
// in no stack of its own kind and no free slot.
enum class PickupRefusal : std::uint8_t { NoSlot = 0, NoRoom = 1 };

// What picking an item up does (the one rule: the authority's pickup, the Client's prompt, a merchant's and the stash's
// placing into a save; inventory-i2 declaration 4.5, inventory-i4-move declaration 4.4), through the places in their
// order (ItemTree::Places):
//   - an item that does not stack goes whole into the first free place of a kind it goes in;
//   - a stack adds its rounds to the holder's stacks of the same item, in the places' order, each up to the item's
//     stack; what is left goes whole into the first free place of its kinds; what is left after that stays where it
//     was (the same entity, its count the rest).
// height: how deep the item's own tree goes (1: nothing inside it; ItemTree::HeightOf); a place it would go deeper
// than kMaxCarriedDepth from is not free for it. refused: nothing moves. Otherwise: merges, the count each held stack
// gains; into and slot, the holder and slot the item itself goes into (slot 0: it does not); left, the count that
// stays (0: none stays, or it moved whole).
struct PickupPlan final {
    std::optional<PickupRefusal> refused;
    std::vector<std::pair<K::EntityId, std::uint32_t>> merges;
    std::uint32_t slot = 0;
    std::uint32_t left = 0;
    K::EntityId into = 0;
};
[[nodiscard]] PickupPlan PlanPickup(const GameRules& rules, const ItemTree& tree, const Item& item, std::optional<std::uint32_t> count,
                                    std::uint32_t height);

} // namespace object_fps_pvp::world
