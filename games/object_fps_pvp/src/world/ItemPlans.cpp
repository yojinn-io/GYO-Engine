#include "object_fps_pvp/world/ItemPlans.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>

namespace object_fps_pvp::world {

PickupPlan PlanPickup(const GameRules& rules, const std::span<const HeldEntry> held, const Item& item, const std::optional<std::uint32_t> count,
                      const std::uint32_t height) {
    PickupPlan plan;
    const sim::ItemDefinition& definition = rules.items[item.definition];
    const std::vector<HeldPlace> places = PlacesInOrder(rules, held);
    // Whether a place is free for the item: of a kind it goes in, nothing in it, and its tree no deeper than
    // kMaxCarriedDepth from there.
    const auto free = [&](const HeldPlace& place) {
        if (place.depth + height - 1 > kMaxCarriedDepth) return false;
        if (std::find(definition.slots.begin(), definition.slots.end(), place.kind) == definition.slots.end()) return false;
        return std::none_of(held.begin(), held.end(), [&](const HeldEntry& entry) { return entry.in == place.in && entry.slot == place.slot; });
    };
    const auto putInto = [&](const HeldPlace& place) {
        plan.into = place.in;
        plan.slot = place.slot;
    };
    // An item that stacks has its count (every stackable item is made with a Stack): a caller without one is wrong.
    GYO_ASSERT(!definition.stack || count.has_value());
    if (!definition.stack) {
        const auto found = std::find_if(places.begin(), places.end(), free);
        if (found == places.end()) {
            plan.refused = PickupRefusal::NoSlot;
        } else {
            putInto(*found);
        }
        return plan;
    }
    // A stack, holder by holder in the places' order (the character's slots, then each container's): first into that
    // holder's stacks of the same item by slot, each up to the item's stack, then what is left whole into its first free
    // slot; only what does not fit there goes on to the next holder (the pockets full, into the pack).
    std::uint32_t rest = count.value_or(0);
    for (auto group = places.begin(); group != places.end() && rest != 0;) {
        const K::EntityId in = group->in;
        const auto end = std::find_if(group, places.end(), [&](const HeldPlace& place) { return place.in != in; });
        for (auto place = group; place != end && rest != 0; ++place) {
            for (const HeldEntry& entry : held) {
                if (entry.in != in || entry.slot != place->slot || entry.item.definition != item.definition || !entry.count) continue;
                if (*entry.count >= *definition.stack) continue;
                const std::uint32_t added = std::min(rest, *definition.stack - *entry.count);
                plan.merges.emplace_back(entry.id, added);
                rest -= added;
            }
        }
        if (rest != 0) {
            if (const auto found = std::find_if(group, end, free); found != end) {
                putInto(*found);
                return plan;
            }
        }
        group = end;
    }
    if (rest == 0) return plan;
    if (plan.merges.empty()) {
        plan.refused = PickupRefusal::NoRoom;
        return plan;
    }
    plan.left = rest;
    return plan;
}

} // namespace object_fps_pvp::world
