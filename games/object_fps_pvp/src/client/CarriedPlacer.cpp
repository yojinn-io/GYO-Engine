#include "object_fps_pvp/client/CarriedPlacer.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

CarriedPlacer::CarriedPlacer(const PW::GameRules& rules, const std::span<const PW::CarriedItem> carried)
    : rules_(rules), carried_(carried.begin(), carried.end()), tree_(rules, kRoot, rules.slots, 0, {}) {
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
    walk(walk, carried_, rules_.slots, kRoot);
    tree_ = PW::ItemTree(rules_, kRoot, rules_.slots, 0, std::move(held));
}

std::span<const std::size_t> CarriedPlacer::PathOf(const GYO::Kernel::EntityId id) const noexcept {
    if (id == 0 || id > paths_.size()) return {};
    return paths_[id - 1];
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
        PW::PlanPickup(rules_, tree_, PW::Item{item.definition}, stacks ? std::optional<std::uint32_t>(item.count) : std::nullopt, height);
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
        const bool inContainer = plan.into != kRoot;
        std::vector<PW::CarriedItem>& list = inContainer ? At(static_cast<std::size_t>(plan.into)).contents : carried_;
        const std::string slot = tree_.SlotsOf(plan.into)[plan.slot - 1].name;
        list.push_back(PW::CarriedItem{rules_.items[item.definition].id, slot, item.rounds, stacks ? item.count - merged : 0,
                                       std::vector<PW::CarriedItem>(contents.begin(), contents.end())});
        placed.slots.push_back(slot);
    }
    Index();
    placed.left = plan.left;
    return placed;
}

std::optional<PW::PlaceProblem> CarriedPlacer::PlaceIn(const PW::PickupContent& item, const std::span<const PW::CarriedItem> contents,
                                                       const std::span<const std::size_t> holder, const std::string_view slot) {
    GYO::Kernel::EntityId into = kRoot;
    if (!holder.empty()) {
        const auto found = std::find_if(paths_.begin(), paths_.end(), [&](const std::vector<std::size_t>& path) {
            return std::equal(path.begin(), path.end(), holder.begin(), holder.end());
        });
        if (found == paths_.end()) return PW::PlaceProblem::NoSuchSlot;
        into = static_cast<GYO::Kernel::EntityId>(found - paths_.begin()) + 1;
    }
    const std::span<const sim::EquipmentSlot> slots = tree_.SlotsOf(into);
    const auto named = std::find_if(slots.begin(), slots.end(), [&](const sim::EquipmentSlot& s) { return s.name == slot; });
    const std::uint32_t number = named == slots.end() ? 0 : static_cast<std::uint32_t>(named - slots.begin()) + 1;
    const PW::Placing placing{PW::Item{item.definition}, std::nullopt, static_cast<std::uint32_t>(1 + PW::CarriedHeight(contents))};
    if (const std::optional<PW::PlaceProblem> problem = PW::CheckPlace(rules_, tree_, placing, into, number)) return problem;
    const bool stacks = rules_.items[item.definition].stack.has_value();
    std::vector<PW::CarriedItem>& list = into != kRoot ? At(static_cast<std::size_t>(into)).contents : carried_;
    list.push_back(PW::CarriedItem{rules_.items[item.definition].id, std::string(slot), item.rounds, stacks ? item.count : 0,
                                   std::vector<PW::CarriedItem>(contents.begin(), contents.end())});
    Index();
    return std::nullopt;
}

} // namespace object_fps_pvp::client
