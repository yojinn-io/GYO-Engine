#include "object_fps_pvp/client/CarriedPlacer.hpp"

#include <algorithm>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

CarriedPlacer::CarriedPlacer(const PW::GameRules& rules, const std::span<const PW::CarriedItem> carried)
    : rules_(rules), carried_(carried.begin(), carried.end()) {
    Index();
}

void CarriedPlacer::Index() {
    held_.clear();
    paths_.clear();
    // An item the rules do not know is no definition's; a slot its holder does not have is none (0).
    const auto unknown = static_cast<std::uint32_t>(rules_.items.size());
    const auto slotIn = [](const std::vector<sim::EquipmentSlot>& slots, const std::string& name) -> std::uint32_t {
        const auto found = std::find_if(slots.begin(), slots.end(), [&](const sim::EquipmentSlot& slot) { return slot.name == name; });
        return found == slots.end() ? 0 : static_cast<std::uint32_t>(found - slots.begin()) + 1;
    };
    std::vector<std::size_t> path;
    const auto walk = [&](const auto& self, const std::vector<PW::CarriedItem>& list, const std::vector<sim::EquipmentSlot>& slots,
                          const GYO::Kernel::EntityId in) -> void {
        for (std::size_t i = 0; i < list.size(); ++i) {
            const PW::CarriedItem& item = list[i];
            const std::optional<std::uint32_t> definition = PW::FindItem(rules_, item.item);
            const bool stacks = definition && rules_.items[*definition].stack.has_value();
            const auto id = static_cast<GYO::Kernel::EntityId>(held_.size() + 1);
            path.push_back(i);
            held_.push_back(PW::HeldEntry{.id = id,
                                          .slot = slotIn(slots, item.slot),
                                          .item = PW::Item{definition.value_or(unknown)},
                                          .count = stacks ? std::optional<std::uint32_t>(item.count) : std::nullopt,
                                          .in = in});
            paths_.push_back(path);
            if (definition && path.size() < PW::kMaxCarriedDepth) self(self, item.contents, rules_.items[*definition].container, id);
            path.pop_back();
        }
    };
    walk(walk, carried_, rules_.slots, 0);
}

PW::CarriedItem& CarriedPlacer::At(const std::size_t id) {
    const std::vector<std::size_t>& path = paths_[id - 1];
    PW::CarriedItem* item = &carried_[path.front()];
    for (std::size_t i = 1; i < path.size(); ++i) item = &item->contents[path[i]];
    return *item;
}

PlacedItem CarriedPlacer::Place(const PW::PickupContent& item, const std::span<const PW::CarriedItem> contents) {
    const bool stacks = rules_.items[item.definition].stack.has_value();
    const auto height = static_cast<std::uint32_t>(1 + PW::CarriedHeight(contents));
    const PW::PickupPlan plan =
        PW::PlanPickup(rules_, held_, PW::Item{item.definition}, stacks ? std::optional<std::uint32_t>(item.count) : std::nullopt, height);
    PlacedItem placed;
    if (plan.refused) {
        placed.refused = plan.refused;
        return placed;
    }
    std::uint32_t merged = 0;
    for (const auto& [id, added] : plan.merges) {
        PW::CarriedItem& stack = At(static_cast<std::size_t>(id));
        stack.count += added;
        placed.slots.push_back(stack.slot);
        merged += added;
    }
    if (plan.slot != 0) {
        const bool inContainer = plan.into != 0;
        std::vector<PW::CarriedItem>& list = inContainer ? At(static_cast<std::size_t>(plan.into)).contents : carried_;
        const std::vector<sim::EquipmentSlot>& slots =
            inContainer ? rules_.items[held_[static_cast<std::size_t>(plan.into) - 1].item.definition].container : rules_.slots;
        const std::string slot = slots[plan.slot - 1].name;
        list.push_back(PW::CarriedItem{rules_.items[item.definition].id, slot, item.rounds, stacks ? item.count - merged : 0,
                                       std::vector<PW::CarriedItem>(contents.begin(), contents.end())});
        placed.slots.push_back(slot);
    }
    Index();
    placed.left = plan.left;
    return placed;
}

} // namespace object_fps_pvp::client
