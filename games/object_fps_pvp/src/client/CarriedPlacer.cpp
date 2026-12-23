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

GYO::Kernel::EntityId CarriedPlacer::IdOf(const std::span<const std::size_t> path) const {
    if (path.empty()) return kRoot;
    const auto found = std::find_if(paths_.begin(), paths_.end(), [&](const std::vector<std::size_t>& each) {
        return std::equal(each.begin(), each.end(), path.begin(), path.end());
    });
    return found == paths_.end() ? 0 : static_cast<GYO::Kernel::EntityId>(found - paths_.begin()) + 1;
}

std::uint32_t CarriedPlacer::SlotOf(const GYO::Kernel::EntityId holder, const std::string_view slot) const {
    const std::span<const sim::EquipmentSlot> slots = tree_.SlotsOf(holder);
    const auto named = std::find_if(slots.begin(), slots.end(), [&](const sim::EquipmentSlot& s) { return s.name == slot; });
    return named == slots.end() ? 0 : static_cast<std::uint32_t>(named - slots.begin()) + 1;
}

GYO::Kernel::EntityId CarriedPlacer::InSlot(const std::span<const std::size_t> holder, const std::string_view slot) const {
    const GYO::Kernel::EntityId into = IdOf(holder);
    const std::uint32_t number = into != 0 ? SlotOf(into, slot) : 0;
    const PW::HeldEntry* there = number != 0 ? tree_.In(into, number) : nullptr;
    return there != nullptr ? there->id : 0;
}

std::optional<std::uint32_t> CarriedPlacer::PutOnto(const std::span<const std::size_t> item, const std::span<const std::size_t> holder,
                                                    const std::string_view slot) {
    const GYO::Kernel::EntityId id = item.empty() ? 0 : IdOf(item);
    const GYO::Kernel::EntityId there = InSlot(holder, slot);
    // PlanMove reads items the rules know.
    const auto known = [&](const GYO::Kernel::EntityId each) { return each != 0 && tree_.DefinitionOf(tree_.Find(each)->item) != nullptr; };
    if (!known(id) || !known(there)) return std::nullopt;
    const GYO::Kernel::EntityId into = IdOf(holder);
    const PW::MoveDecision decision =
        PW::PlanMove(PW::MoveReach{tree_, std::nullopt}, PW::ItemOp{PW::ItemOpKind::Move, id, into, SlotOf(into, slot), 0});
    const PW::MovePlan* plan = std::get_if<PW::MovePlan>(&decision);
    if (plan == nullptr) return std::nullopt;
    PW::CarriedItem& moved = At(static_cast<std::size_t>(id));
    PW::CarriedItem& onto = At(static_cast<std::size_t>(there));
    if (const PW::MoveCount* added = std::get_if<PW::MoveCount>(&plan->effect)) {
        onto.count += added->count;
        moved.count -= added->count;
        if (moved.count == 0) {
            const std::vector<std::size_t> path(item.begin(), item.end());
            const std::span<const std::size_t> in(path.data(), path.size() - 1);
            std::vector<PW::CarriedItem>& list = in.empty() ? carried_ : At(static_cast<std::size_t>(IdOf(in))).contents;
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(path.back()));
        }
    } else if (std::holds_alternative<PW::SwapItems>(plan->effect)) {
        // Neither is inside the other: each keeps its place in its list, and the slots stay with the places.
        std::swap(moved, onto);
        std::swap(moved.slot, onto.slot);
    } else {
        return std::nullopt;
    }
    Index();
    return plan->left;
}

PlacedItem CarriedPlacer::Place(const PW::PickupContent& item, const std::span<const PW::CarriedItem> contents) {
    const bool stacks = rules_.items[item.definition].stack.has_value();
    const auto height = static_cast<std::uint32_t>(1 + PW::CarriedHeight(contents));
    // The item given is in no list yet: the plan names it by a number none of the tree's items has.
    const auto given = static_cast<GYO::Kernel::EntityId>(paths_.size() + 1);
    const PW::PickupPlan plan =
        PW::PlanPickup(tree_, given, PW::Item{item.definition}, stacks ? std::optional<std::uint32_t>(item.count) : std::nullopt, height);
    PlacedItem placed;
    if (plan.refused) {
        placed.refused = plan.refused;
        return placed;
    }
    // The effects in their order: the stacks added to, then the place the item goes into whole (what is left of it).
    std::uint32_t merged = 0;
    for (const PW::MoveEffect& effect : plan.effects) {
        std::visit(PW::EachEffect{[&](const PW::MoveCount& added) {
                                      PW::CarriedItem& stack = At(static_cast<std::size_t>(added.onto));
                                      stack.count += added.count;
                                      placed.slots.push_back(stack.slot);
                                      merged += added.count;
                                  },
                                  [&](const PW::PlaceItem& whole) {
                                      const bool inContainer = whole.holder != kRoot;
                                      std::vector<PW::CarriedItem>& list = inContainer ? At(static_cast<std::size_t>(whole.holder)).contents : carried_;
                                      const std::string slot = tree_.SlotsOf(whole.holder)[whole.slot - 1].name;
                                      list.push_back(PW::CarriedItem{rules_.items[item.definition].id, slot, item.rounds, stacks ? item.count - merged : 0,
                                                                     std::vector<PW::CarriedItem>(contents.begin(), contents.end())});
                                      placed.slots.push_back(slot);
                                  },
                                  // A pickup makes no other effect.
                                  [](const std::monostate&) {}, [](const PW::SplitNew&) {}, [](const PW::SwapItems&) {},
                                  [](const PW::DetachItem&) {}},
                   effect);
    }
    Index();
    placed.left = plan.left;
    return placed;
}

std::optional<PW::PlaceProblem> CarriedPlacer::PlaceIn(const PW::PickupContent& item, const std::span<const PW::CarriedItem> contents,
                                                       const std::span<const std::size_t> holder, const std::string_view slot) {
    const GYO::Kernel::EntityId into = IdOf(holder);
    if (into == 0) return PW::PlaceProblem::NoSuchSlot;
    const std::uint32_t number = SlotOf(into, slot);
    const PW::Placing placing{PW::Item{item.definition}, std::nullopt, static_cast<std::uint32_t>(1 + PW::CarriedHeight(contents))};
    if (const std::optional<PW::PlaceProblem> problem = PW::CheckPlace(tree_, placing, into, number)) return problem;
    const bool stacks = rules_.items[item.definition].stack.has_value();
    std::vector<PW::CarriedItem>& list = into != kRoot ? At(static_cast<std::size_t>(into)).contents : carried_;
    list.push_back(PW::CarriedItem{rules_.items[item.definition].id, std::string(slot), item.rounds, stacks ? item.count : 0,
                                   std::vector<PW::CarriedItem>(contents.begin(), contents.end())});
    Index();
    return std::nullopt;
}

} // namespace object_fps_pvp::client
