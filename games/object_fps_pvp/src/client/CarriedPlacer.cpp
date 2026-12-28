#include "object_fps_pvp/client/CarriedPlacer.hpp"

#include "engine/base/Assert.hpp"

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
    const std::span<const sim::EquipmentSlot> slots = tree_.AllSlotsOf(holder);
    const auto named = std::find_if(slots.begin(), slots.end(), [&](const sim::EquipmentSlot& s) { return s.name == slot; });
    return named == slots.end() ? 0 : static_cast<std::uint32_t>(named - slots.begin()) + 1;
}

std::string CarriedPlacer::NameOf(const GYO::Kernel::EntityId holder, const std::uint32_t slot) const { return tree_.AllSlotsOf(holder)[slot - 1].name; }

GYO::Kernel::EntityId CarriedPlacer::InSlot(const std::span<const std::size_t> holder, const std::string_view slot) const {
    const GYO::Kernel::EntityId into = IdOf(holder);
    const std::uint32_t number = into != 0 ? SlotOf(into, slot) : 0;
    const PW::HeldEntry* there = number != 0 ? tree_.In(into, number) : nullptr;
    return there != nullptr ? there->id : 0;
}

std::vector<PW::CarriedItem>& CarriedPlacer::ContentsOf(const GYO::Kernel::EntityId holder) {
    return holder == kRoot ? carried_ : At(static_cast<std::size_t>(holder)).contents;
}

void CarriedPlacer::Erase(const GYO::Kernel::EntityId id) {
    const std::span<const std::size_t> path = paths_[id - 1];
    std::vector<PW::CarriedItem>& list = ContentsOf(IdOf(path.first(path.size() - 1)));
    list.erase(list.begin() + static_cast<std::ptrdiff_t>(path.back()));
}

MovedItem CarriedPlacer::Move(const std::span<const std::size_t> item, const std::span<const std::size_t> holder, const std::optional<std::string_view> slot) {
    const GYO::Kernel::EntityId id = item.empty() ? 0 : IdOf(item);
    if (id == 0) return MovedItem{PW::ItemRefusal::Gone, {}, 0};
    const GYO::Kernel::EntityId into = IdOf(holder);
    if (into == 0) return MovedItem{PW::ItemRefusal::NoSuchSlot, {}, 0};
    const PW::ItemOp op = slot ? PW::ItemOp{.kind = PW::ItemOpKind::Move, .item = id, .holder = into, .slot = SlotOf(into, *slot)}
                               : PW::ItemOp{.kind = PW::ItemOpKind::Stow, .item = id, .holder = into};
    const PW::MoveDecision decision = PW::PlanMove(PW::MoveReach{tree_, std::nullopt}, op);
    if (const PW::ItemRefusal* refused = std::get_if<PW::ItemRefusal>(&decision)) return MovedItem{*refused, {}, 0};
    const PW::MovePlan& plan = std::get<PW::MovePlan>(decision);  // the item is in the tree
    MovedItem done{std::nullopt, {}, plan.left};
    // The paths are the list's as it was: only the last effect takes an item out of its list.
    for (const PW::MoveEffect& effect : plan.effects) {
        std::visit(PW::EachEffect{[&](const PW::PlaceItem& place) {
                                      PW::CarriedItem moved = At(static_cast<std::size_t>(id));
                                      moved.slot = NameOf(into, place.slot);
                                      done.slots.push_back(moved.slot);
                                      ContentsOf(into).push_back(std::move(moved));
                                      Erase(id);
                                  },
                                  [&](const PW::MoveCount& added) {
                                      PW::CarriedItem& moved = At(static_cast<std::size_t>(id));
                                      PW::CarriedItem& onto = At(static_cast<std::size_t>(added.onto));
                                      done.slots.push_back(onto.slot);
                                      onto.count += added.count;
                                      moved.count -= added.count;
                                      if (moved.count == 0) Erase(id);
                                  },
                                  [&](const PW::SwapItems& swap) {
                                      // Neither is inside the other: each keeps its place in its list, and the slots stay with the places.
                                      PW::CarriedItem& moved = At(static_cast<std::size_t>(id));
                                      PW::CarriedItem& with = At(static_cast<std::size_t>(swap.with));
                                      done.slots.push_back(with.slot);
                                      std::swap(moved, with);
                                      std::swap(moved.slot, with.slot);
                                  },
                                  // Neither a move nor a stow of the whole item splits or drops.
                                  [](const PW::SplitNew&) { GYO_UNREACHABLE(); }, [](const PW::DetachItem&) { GYO_UNREACHABLE(); }},
                   effect);
    }
    Index();
    return done;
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

PlacedIn CarriedPlacer::PlaceIn(const PW::PickupContent& item, const std::span<const PW::CarriedItem> contents, const std::span<const std::size_t> holder,
                                const std::optional<std::string_view> slot) {
    const GYO::Kernel::EntityId into = IdOf(holder);
    // The character's own slots are named, as a Stow in the World (PlanMove).
    if (into == 0 || (!slot && into == kRoot)) return PlacedIn{PW::PlaceProblem::NoSuchSlot, {}, 0};
    const PW::Placing placing{PW::Item{item.definition}, std::nullopt, static_cast<std::uint32_t>(1 + PW::CarriedHeight(contents))};
    const bool stacks = rules_.items[item.definition].stack.has_value();
    PW::HolderTakes takes;
    if (slot) {
        takes.slot = SlotOf(into, *slot);
        takes.problem = PW::CheckPlace(tree_, placing, into, takes.slot);
    } else {
        takes = PW::TakenBy(tree_, placing, stacks ? std::optional<std::uint32_t>(item.count) : std::nullopt, into);
    }
    if (takes.problem) return PlacedIn{takes.problem, {}, 0};
    std::vector<PW::MoveEffect> effects;
    for (const PW::HolderTakes::Onto& onto : takes.onto) effects.emplace_back(PW::MoveCount{Given(), onto.stack, onto.count});
    if (takes.slot != 0) effects.emplace_back(PW::PlaceItem{Given(), into, takes.slot});
    return PlacedIn{std::nullopt, Put(item, contents, effects), takes.left};
}

CarriedPlace CarriedPlaceOf(const PW::ItemTree& tree, const GYO::Kernel::EntityId item) {
    CarriedPlace place;
    for (const PW::HeldEntry* at = tree.Find(item); at != nullptr; at = tree.Find(at->in)) place.push_back(at->slot);
    std::ranges::reverse(place);
    return place;
}

GYO::Kernel::EntityId Followed(const PW::ItemTree& was, const PW::ItemTree& now, const GYO::Kernel::EntityId id, const std::optional<CarriedPlace>& from,
                               const std::optional<CarriedPlace>& to) {
    const PW::HeldEntry* before = was.Find(id);
    if (before == nullptr) return 0;
    CarriedPlace place = CarriedPlaceOf(was, id);
    const auto in = [&](const std::optional<CarriedPlace>& holder) {
        return holder && holder->size() <= place.size() && std::equal(holder->begin(), holder->end(), place.begin());
    };
    // What went from one place to another took with it what is inside it.
    const auto went = [&](const CarriedPlace& left, const std::optional<CarriedPlace>& there) {
        if (!there) return false;
        CarriedPlace after = *there;
        after.insert(after.end(), place.begin() + static_cast<std::ptrdiff_t>(left.size()), place.end());
        place = std::move(after);
        return true;
    };
    if (in(from) ? !went(*from, to) : in(to) && !went(*to, from)) return 0;
    GYO::Kernel::EntityId at = now.Root();
    const PW::HeldEntry* after = nullptr;
    for (const std::uint32_t slot : place) {
        after = now.In(at, slot);
        if (after == nullptr) return 0;
        at = after->id;
    }
    return after != nullptr && after->item.definition == before->item.definition ? after->id : 0;
}

} // namespace object_fps_pvp::client
