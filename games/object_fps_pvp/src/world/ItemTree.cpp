#include "object_fps_pvp/world/ItemTree.hpp"

#include <algorithm>

namespace object_fps_pvp::world {

std::vector<HeldPlace> PlacesInOrder(const GameRules& rules, const std::span<const HeldEntry> held) {
    return PlacesInOrder(rules, held, rules.slots);
}

std::vector<HeldPlace> PlacesInOrder(const GameRules& rules, const std::span<const HeldEntry> held, const std::span<const sim::EquipmentSlot> own) {
    std::vector<HeldPlace> places;
    for (std::size_t i = 0; i < own.size(); ++i) places.push_back(HeldPlace{0, static_cast<std::uint32_t>(i + 1), own[i].kind, 1});
    // The containers directly in one holder (0: the holder itself), by slot.
    const auto containersIn = [&](const K::EntityId in) {
        std::vector<const HeldEntry*> found;
        for (const HeldEntry& entry : held) {
            if (entry.in != in || entry.item.definition >= rules.items.size()) continue;
            if (!rules.items[entry.item.definition].container.empty()) found.push_back(&entry);
        }
        std::sort(found.begin(), found.end(), [](const HeldEntry* a, const HeldEntry* b) { return a->slot < b->slot; });
        return found;
    };
    // A container's own slots, then the containers inside it; depth: how deep an item put in its slots is.
    const auto visit = [&](const auto& self, const HeldEntry& container, const std::uint32_t depth) -> void {
        if (depth > kMaxCarriedDepth) return;
        const std::vector<sim::EquipmentSlot>& slots = rules.items[container.item.definition].container;
        for (std::size_t i = 0; i < slots.size(); ++i) places.push_back(HeldPlace{container.id, static_cast<std::uint32_t>(i + 1), slots[i].kind, depth});
        for (const HeldEntry* inner : containersIn(container.id)) self(self, *inner, depth + 1);
    };
    for (const HeldEntry* container : containersIn(0)) visit(visit, *container, 2);
    return places;
}

} // namespace object_fps_pvp::world
