#include "object_fps_pvp/client/CarriedPlacer.hpp"

#include <algorithm>
#include <utility>
#include <variant>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

CarriedPlacer::CarriedPlacer(const PW::GameRules& rules, const std::span<const PW::CarriedItem> carried)
    : rules_(rules), carried_(carried.begin(), carried.end()), tree_(rules, kRoot, rules.characters.Player().equipmentSlots, 0, {}) {
    Index();
}

void CarriedPlacer::Index() {
    std::vector<PW::HeldEntry> held;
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
            const auto id = static_cast<GYO::Kernel::EntityId>(held.size() + 1);
            path.push_back(i);
            held.push_back(PW::HeldEntry{.id = id,
                                         .slot = slotIn(slots, item.slot),
                                         .item = PW::Item{definition.value_or(unknown)},
                                         .count = stacks ? std::optional<std::uint32_t>(item.count) : std::nullopt,
                                         .in = in});
            paths_.push_back(path);
            if (definition && path.size() < PW::kMaxCarriedDepth) self(self, item.contents, rules_.items[*definition].container, id);
            path.pop_back();
        }
    };
    walk(walk, carried_, rules_.characters.Player().equipmentSlots, kRoot);
    tree_ = PW::ItemTree(rules_, kRoot, rules_.characters.Player().equipmentSlots, 0, std::move(held));
}

PW::CarriedItem& CarriedPlacer::At(const std::size_t id) {
    const std::vector<std::size_t>& path = paths_[id - 1];
    PW::CarriedItem* item = &carried_[path.front()];
    for (std::size_t i = 1; i < path.size(); ++i) item = &item->contents[path[i]];
    return *item;
}

std::string CarriedPlacer::NameOf(const GYO::Kernel::EntityId holder, const std::uint32_t slot) const { return tree_.AllSlotsOf(holder)[slot - 1].name; }

std::vector<PW::CarriedItem>& CarriedPlacer::ContentsOf(const GYO::Kernel::EntityId holder) {
    return holder == kRoot ? carried_ : At(static_cast<std::size_t>(holder)).contents;
}

std::vector<std::string> CarriedPlacer::Put(const PW::PickupContent& item, const std::span<const PW::CarriedItem> contents, const std::span<const PW::MoveEffect> effects) {
    const bool stacks = rules_.items[item.definition].stack.has_value();
    std::vector<std::string> slots;
    // The effects in their order: the stacks added to, then the place the item goes into whole (what is left of it).
    std::uint32_t merged = 0;
    for (const PW::MoveEffect& effect : effects) {
        std::visit(PW::EachEffect{[&](const PW::MoveCount& added) {
                                      PW::CarriedItem& stack = At(static_cast<std::size_t>(added.onto));
                                      stack.count += added.count;
                                      slots.push_back(stack.slot);
                                      merged += added.count;
                                  },
                                  [&](const PW::PlaceItem& whole) {
                                      slots.push_back(NameOf(whole.holder, whole.slot));
                                      ContentsOf(whole.holder).push_back(PW::CarriedItem{rules_.items[item.definition].id, slots.back(), item.rounds, stacks ? item.count - merged : 0,
                                                                                            std::vector<PW::CarriedItem>(contents.begin(), contents.end())});
                                  },
                                  // An item given makes no other effect.
                                  [](const PW::SplitNew&) {}, [](const PW::SwapItems&) {}, [](const PW::DetachItem&) {}},
                   effect);
    }
    Index();
    return slots;
}

PlacedItem CarriedPlacer::Place(const PW::PickupContent& item, const std::span<const PW::CarriedItem> contents) {
    const bool stacks = rules_.items[item.definition].stack.has_value();
    const auto height = static_cast<std::uint32_t>(1 + PW::CarriedHeight(contents));
    const PW::PickupPlan plan =
        PW::PlanPickup(tree_, Given(), PW::Item{item.definition}, stacks ? std::optional<std::uint32_t>(item.count) : std::nullopt, height);
    if (plan.refused) return PlacedItem{plan.refused, {}, 0};
    return PlacedItem{std::nullopt, Put(item, contents, plan.effects), plan.left};
}

} // namespace object_fps_pvp::client
