#include "object_fps_pvp/client/CarriedPlacer.hpp"

#include <algorithm>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

CarriedPlacer::CarriedPlacer(const PW::GameRules& rules, const std::span<const PW::CarriedItem> carried)
    : rules_(rules), carried_(carried.begin(), carried.end()) {
    for (std::size_t at = 0; at < carried_.size(); ++at) held_.push_back(EntryOf(at));
}

PW::HeldEntry CarriedPlacer::EntryOf(const std::size_t at) const {
    const PW::CarriedItem& item = carried_[at];
    // An item the rules do not know is no definition's; a slot the character does not have is none (0).
    const auto unknown = static_cast<std::uint32_t>(rules_.items.size());
    const auto found = std::find_if(rules_.slots.begin(), rules_.slots.end(), [&](const sim::EquipmentSlot& slot) { return slot.name == item.slot; });
    const std::uint32_t slot = found == rules_.slots.end() ? 0 : static_cast<std::uint32_t>(found - rules_.slots.begin()) + 1;
    const std::optional<std::uint32_t> definition = PW::FindItem(rules_, item.item);
    const bool stacks = definition && rules_.items[*definition].stack.has_value();
    return PW::HeldEntry{.id = static_cast<GYO::Kernel::EntityId>(at + 1),
                         .slot = slot,
                         .item = PW::Item{definition.value_or(unknown)},
                         .count = stacks ? std::optional<std::uint32_t>(item.count) : std::nullopt};
}

PlacedItem CarriedPlacer::Place(const PW::PickupContent& item, const std::span<const PW::CarriedItem> contents) {
    const bool stacks = rules_.items[item.definition].stack.has_value();
    const PW::PickupPlan plan = PW::PlanPickup(rules_, held_, PW::Item{item.definition}, stacks ? std::optional<std::uint32_t>(item.count) : std::nullopt);
    PlacedItem placed;
    if (plan.refused) {
        placed.refused = plan.refused;
        return placed;
    }
    std::uint32_t merged = 0;
    for (const auto& [id, added] : plan.merges) {
        const std::size_t at = static_cast<std::size_t>(id) - 1;
        carried_[at].count += added;
        held_[at].count = carried_[at].count;
        placed.slots.push_back(carried_[at].slot);
        merged += added;
    }
    if (plan.slot != 0) {
        const std::string& slot = rules_.slots[plan.slot - 1].name;
        carried_.push_back(PW::CarriedItem{rules_.items[item.definition].id, slot, item.rounds, stacks ? item.count - merged : 0,
                                           std::vector<PW::CarriedItem>(contents.begin(), contents.end())});
        held_.push_back(EntryOf(carried_.size() - 1));
        placed.slots.push_back(slot);
    }
    placed.left = plan.left;
    return placed;
}

} // namespace object_fps_pvp::client
