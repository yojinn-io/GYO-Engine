#include "object_fps_pvp/world/Carried.hpp"

#include "object_fps_pvp/world/FinalStats.hpp"

#include <algorithm>

namespace object_fps_pvp::world {

std::size_t CarriedCount(const std::span<const CarriedItem> list) {
    std::size_t count = 0;
    for (const CarriedItem& entry : list) count += 1 + CarriedCount(entry.contents);
    return count;
}

std::size_t CarriedHeight(const std::span<const CarriedItem> list) {
    std::size_t height = 0;
    for (const CarriedItem& entry : list) height = std::max(height, 1 + CarriedHeight(entry.contents));
    return height;
}

bool CanWield(const GameRules& rules, const std::uint32_t slot) {
    const std::vector<sim::EquipmentSlot>& slots = rules.characters.Player().equipmentSlots;
    return slot != 0 && slot <= slots.size() && slots[slot - 1].wield;
}

bool HoldsIn(const GameRules& rules, const sim::ItemDefinition& item, const sim::EquipmentSlot* slot) {
    if (slot != nullptr && slot->wear) return true;
    return std::none_of(rules.characters.Player().equipmentSlots.begin(), rules.characters.Player().equipmentSlots.end(), [&](const sim::EquipmentSlot& own) { return own.wear && sim::GoesIn(item, own); });
}

bool CanPutAway(const GameRules& rules, const sim::ItemDefinition& item, const bool empty) { return empty || HoldsIn(rules, item, nullptr); }

std::uint32_t FirstWeaponSlot(const GameRules& rules, const std::span<const std::pair<std::uint32_t, Item>> held) {
    std::uint32_t first = 0;
    for (const auto& [slot, item] : held) {
        if (CanWield(rules, slot) && BaseWeaponRules(rules, item) != nullptr && (first == 0 || slot < first)) first = slot;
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

namespace {

// Plans the entries of one holder (parent: its place in the plan; nullopt: the player), whose slots are slots, numbering
// each in pre-order from next (advanced past the whole level, what refused entries hold too).
void PlanLevel(const GameRules& rules, const std::uint64_t userId, const std::span<const CarriedItem> list, const std::optional<std::uint32_t> parent,
               const std::span<const sim::EquipmentSlot> slots, const std::string_view holder, CarriedPlan& plan, std::uint32_t& next) {
    std::vector<bool> taken(slots.size(), false);  // the holder's slots its entries took so far
    for (const CarriedItem& entry : list) {
        const std::uint32_t at = next;
        next += 1;
        const auto refuse = [&](std::string reason) {
            plan.refused.push_back(CarriedRefusal{userId, entry.item, entry.slot, std::move(reason), at});
            next += static_cast<std::uint32_t>(CarriedCount(entry.contents));
        };
        const std::optional<std::uint32_t> found = FindItem(rules, entry.item);
        if (!found) {
            refuse("no item has this id");
            continue;
        }
        const sim::ItemDefinition* definition = &rules.items[*found];
        const auto slot = std::find_if(slots.begin(), slots.end(), [&](const sim::EquipmentSlot& s) { return s.name == entry.slot; });
        if (slot == slots.end()) {
            refuse("the " + std::string(holder) + " has no slot of this name");
            continue;
        }
        if (!sim::GoesIn(*definition, *slot)) {
            refuse("the item does not go in a slot of kind '" + slot->kind + "'");
            continue;
        }
        const auto index = static_cast<std::uint32_t>(slot - slots.begin()) + 1;
        if (taken[index - 1]) {
            refuse("an earlier entry took the slot");
            continue;
        }
        std::string reason;
        const std::optional<ItemInstance> instance = PlanInstance(rules, *found, entry.rounds, entry.count, reason);
        if (!instance) {
            refuse(std::move(reason));
            continue;
        }
        if (!entry.contents.empty() && definition->container.empty()) {
            refuse("contents for an item that is not a container");
            continue;
        }
        PlannedItem item;
        item.item = instance->item;
        item.parent = parent;
        item.slot = index;
        item.weapon = instance->weapon;
        item.magazine = instance->magazine;
        item.stack = instance->stack;
        taken[index - 1] = true;
        const auto self = static_cast<std::uint32_t>(plan.items.size());
        plan.items.push_back(std::move(item));
        PlanLevel(rules, userId, entry.contents, self, definition->container, "container", plan, next);
    }
}

} // namespace

CarriedPlan PlanFromFirstSlot(std::vector<ItemInstance> items) {
    CarriedPlan plan;
    plan.items.reserve(items.size());
    for (ItemInstance& made : items) {
        PlannedItem item;
        item.item = made.item;
        item.slot = static_cast<std::uint32_t>(plan.items.size()) + 1;
        item.weapon = made.weapon;
        item.magazine = std::move(made.magazine);
        item.stack = std::move(made.stack);
        plan.items.push_back(std::move(item));
    }
    return plan;
}

CarriedPlan PlanCarried(const GameRules& rules, const std::uint64_t userId, const std::span<const CarriedItem> list) {
    CarriedPlan plan;
    std::uint32_t next = 0;
    PlanLevel(rules, userId, list, std::nullopt, rules.characters.Player().equipmentSlots, "character", plan, next);
    // The player's ActiveItem: among its own slots only (inventory-i4-data declaration 4.5).
    std::vector<std::pair<std::uint32_t, Item>> held;
    for (const PlannedItem& item : plan.items) {
        if (!item.parent) held.emplace_back(item.slot, item.item);
    }
    plan.active = ActiveItem::Holding(FirstWeaponSlot(rules, held));
    return plan;
}

std::optional<CarriedPlan> PlanBrought(const GameRules& rules, const CarriedItem& item) {
    const std::optional<std::uint32_t> found = FindItem(rules, item.item);
    if (!found) return std::nullopt;
    std::string reason;
    const std::optional<ItemInstance> made = PlanInstance(rules, *found, item.rounds, item.count, reason);
    if (!made) return std::nullopt;
    const std::vector<sim::EquipmentSlot>& container = rules.items[*found].container;
    if (!item.contents.empty() && container.empty()) return std::nullopt;
    CarriedPlan plan;
    plan.items.push_back(PlannedItem{made->item, std::nullopt, 0, made->weapon, made->magazine, made->stack});
    std::uint32_t next = 1;
    PlanLevel(rules, 0, item.contents, 0U, container, "container", plan, next);
    if (!plan.refused.empty()) return std::nullopt;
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
