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

std::optional<std::uint32_t> FindItem(const ItemTables& tables, const std::string_view id) {
    const auto definition = std::find_if(tables.items.begin(), tables.items.end(), [&](const sim::ItemDefinition& item) { return item.id == id; });
    if (definition == tables.items.end()) return std::nullopt;
    return static_cast<std::uint32_t>(definition - tables.items.begin());
}

std::optional<std::uint32_t> FindItem(const GameRules& rules, const std::string_view id) { return FindItem(TablesOf(rules), id); }

std::optional<ItemInstance> PlanInstance(const GameRules& rules, const std::uint32_t definition, const std::uint32_t rounds,
                                         const std::uint32_t count, std::string& reason) {
    return PlanInstance(TablesOf(rules), definition, rounds, count, reason);
}

std::optional<ItemInstance> PlanInstance(const ItemTables& tables, const std::uint32_t definition, const std::uint32_t rounds,
                                         const std::uint32_t count, std::string& reason) {
    ItemInstance made;
    made.item = Item{definition};
    const sim::WeaponRules* weapon = BaseWeaponRules(tables, made.item);
    made.weapon = weapon != nullptr;
    if (weapon != nullptr && weapon->magazine) {
        if (rounds > weapon->magazine->capacity) {
            reason = "more rounds than the magazine holds";
            return std::nullopt;
        }
        made.magazine = Magazine{rounds};
    } else if (rounds != 0) {
        reason = "rounds for an item without a magazine";
        return std::nullopt;
    }
    if (const std::optional<std::uint32_t>& stack = tables.items[definition].stack) {
        if (count == 0 || count > *stack) {
            reason = "count is not from 1 to the item's stack";
            return std::nullopt;
        }
        made.stack = Stack{count};
    } else if (count != 0) {
        reason = "count for an item that does not stack";
        return std::nullopt;
    }
    return made;
}

CarriedPlan PlanCarried(const GameRules& rules, const std::uint64_t userId, const std::span<const CarriedItem> list) {
    CarriedPlan plan;
    std::vector<std::pair<std::uint32_t, Item>> made;
    for (std::size_t at = 0; at < list.size(); ++at) {
        const CarriedItem& entry = list[at];
        const auto refuse = [&](std::string reason) {
            plan.refused.push_back(CarriedRefusal{userId, entry.item, entry.slot, std::move(reason), static_cast<std::uint32_t>(at)});
        };
        const std::optional<std::uint32_t> found = FindItem(rules, entry.item);
        if (!found) {
            refuse("no item has this id");
            continue;
        }
        const sim::ItemDefinition* definition = &rules.items[*found];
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
        std::string reason;
        const std::optional<ItemInstance> instance = PlanInstance(rules, *found, entry.rounds, entry.count, reason);
        if (!instance) {
            refuse(std::move(reason));
            continue;
        }
        PlannedItem item;
        item.item = instance->item;
        item.slot = index;
        item.weapon = instance->weapon;
        item.magazine = instance->magazine;
        item.stack = instance->stack;
        made.emplace_back(item.slot, item.item);
        plan.items.push_back(std::move(item));
    }
    plan.active = ActiveItem::Holding(FirstWeaponSlot(rules, made));
    return plan;
}

void PutCarried(K::World& world, const K::EntityId holder, const CarriedPlan& plan, K::EntityId& nextId) {
    const auto made = MakeCarried(
        plan, holder,
        [&](const Item& item, const ItemIn& in) -> GYO::Engine::Base::Result<K::EntityId, K::KernelError> {
            const K::EntityId id = nextId++;
            world.Insert(id, item);
            world.Insert(id, in);
            return id;
        },
        [&](const K::EntityId id, auto component) { world.Insert(id, std::move(component)); });
    static_cast<void>(made);  // inserting at given ids does not fail
    world.Insert(holder, plan.active);
}

std::vector<CarriedItem> CarriedOf(K::World& world, const K::EntityId player) {
    const GameRules* rules = world.Resource<GameRules>();
    if (rules == nullptr) return {};
    return CarriedOf(*rules, world, world, world, player);
}

std::optional<CarriedPlan> TakeCarried(const GameRules& rules, CarriedAtEntry& carried, const std::uint64_t userId) {
    const auto list = carried.byUser.find(userId);
    if (list == carried.byUser.end()) return std::nullopt;
    CarriedPlan plan = PlanCarried(rules, userId, list->second);
    carried.byUser.erase(list);
    carried.refused.insert(carried.refused.end(), plan.refused.begin(), plan.refused.end());
    return plan;
}

} // namespace object_fps_pvp::world
