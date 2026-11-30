#include "object_fps_pvp/world/Carried.hpp"

#include "object_fps_pvp/world/FinalStats.hpp"

#include <algorithm>

namespace object_fps_pvp::world {

void HashValue(K::Hasher&, const CarriedAtEntry&) {}

std::uint32_t FirstWeaponSlot(const GameRules& rules, const std::span<const std::pair<std::uint32_t, Item>> held) {
    std::uint32_t first = 0;
    for (const auto& [slot, item] : held) {
        if (slot != 0 && BaseWeaponRules(rules, item) != nullptr && (first == 0 || slot < first)) first = slot;
    }
    return first;
}

CarriedPlan PlanCarried(const GameRules& rules, const std::uint64_t userId, const std::span<const CarriedItem> list) {
    CarriedPlan plan;
    std::vector<std::pair<std::uint32_t, Item>> made;
    for (const CarriedItem& entry : list) {
        const auto refuse = [&](std::string reason) { plan.refused.push_back(CarriedRefusal{userId, entry.item, entry.slot, std::move(reason)}); };
        const auto definition = std::find_if(rules.items.begin(), rules.items.end(), [&](const sim::ItemDefinition& item) { return item.id == entry.item; });
        if (definition == rules.items.end()) {
            refuse("no item has this id");
            continue;
        }
        const auto slot = std::find_if(rules.slots.begin(), rules.slots.end(), [&](const sim::EquipmentSlot& s) { return s.name == entry.slot; });
        if (slot == rules.slots.end()) {
            refuse("the character has no slot of this name");
            continue;
        }
        if (std::find(definition->slots.begin(), definition->slots.end(), slot->kind) == definition->slots.end()) {
            refuse("the item does not go in a slot of kind '" + slot->kind + "'");
            continue;
        }
        const auto index = static_cast<std::uint32_t>(slot - rules.slots.begin()) + 1;
        if (std::any_of(plan.items.begin(), plan.items.end(), [&](const PlannedItem& item) { return item.slot == index; })) {
            refuse("an earlier entry took the slot");
            continue;
        }
        PlannedItem item;
        item.item = Item{static_cast<std::uint32_t>(definition - rules.items.begin())};
        item.slot = index;
        const sim::WeaponRules* weapon = BaseWeaponRules(rules, item.item);
        item.weapon = weapon != nullptr;
        if (weapon != nullptr && weapon->magazine) {
            if (entry.rounds > weapon->magazine->capacity) {
                refuse("more rounds than the magazine holds");
                continue;
            }
            item.magazine = Magazine{entry.rounds};
        } else if (entry.rounds != 0) {
            refuse("rounds for an item without a magazine");
            continue;
        }
        if (definition->stack) {
            if (entry.count == 0 || entry.count > *definition->stack) {
                refuse("count is not from 1 to the item's stack");
                continue;
            }
            item.stack = Stack{entry.count};
        } else if (entry.count != 0) {
            refuse("count for an item that does not stack");
            continue;
        }
        made.emplace_back(item.slot, item.item);
        plan.items.push_back(std::move(item));
    }
    plan.active.slot = FirstWeaponSlot(rules, made);
    return plan;
}

void PutCarried(K::World& world, const K::EntityId holder, const CarriedPlan& plan, K::EntityId& nextId) {
    for (const PlannedItem& item : plan.items) {
        const K::EntityId id = nextId++;
        (void)world.Insert(id, item.item);
        if (item.weapon) (void)world.Insert(id, WeaponTiming{});
        if (item.magazine) (void)world.Insert(id, *item.magazine);
        if (item.stack) (void)world.Insert(id, *item.stack);
        (void)world.Insert(id, ItemIn{holder, item.slot});
    }
    (void)world.Insert(holder, plan.active);
}

} // namespace object_fps_pvp::world
