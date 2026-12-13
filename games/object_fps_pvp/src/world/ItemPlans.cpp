#include "object_fps_pvp/world/ItemPlans.hpp"

#include "object_fps_pvp/world/Search.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <variant>

namespace object_fps_pvp::world {

std::optional<PlaceProblem> CheckPlace(const ItemTree& into, const Placing& what, const K::EntityId holder, const std::uint32_t slot) {
    const std::span<const sim::EquipmentSlot> slots = into.SlotsOf(holder);
    if (slot == 0 || slot > slots.size()) return PlaceProblem::NoSuchSlot;
    // What goes into a place is an item the rules know (on the ground, or in the authority's trees).
    const std::vector<std::string>& kinds = into.DefinitionOf(what.item)->slots;
    if (std::find(kinds.begin(), kinds.end(), slots[slot - 1].kind) == kinds.end()) return PlaceProblem::WrongKind;
    if (what.id && (holder == *what.id || into.Within(holder, *what.id))) return PlaceProblem::Cycle;
    if (into.DepthOf(holder) + what.height > kMaxCarriedDepth) return PlaceProblem::TooDeep;
    const HeldEntry* there = into.In(holder, slot);
    if (there != nullptr && (!what.id || there->id != *what.id)) return PlaceProblem::Taken;
    return std::nullopt;
}

PickupPlan PlanPickup(const ItemTree& tree, const K::EntityId id, const Item& item, const std::optional<std::uint32_t> count,
                      const std::uint32_t height) {
    PickupPlan plan;
    // An item picked up is one the rules know (it lies on the ground, or a merchant or the stash found it by its id).
    const sim::ItemDefinition& definition = *tree.DefinitionOf(item);
    const std::vector<HeldPlace> places = tree.Places();
    const Placing what{item, std::nullopt, height};
    const auto free = [&](const HeldPlace& place) { return !CheckPlace(tree, what, place.holder, place.slot); };
    const auto putInto = [&](const HeldPlace& place) { plan.effects.emplace_back(PlaceItem{id, place.holder, place.slot}); };
    // An item that stacks has its count (every stackable item is made with a Stack): a caller without one is wrong.
    GYO_ASSERT(!definition.stack || count.has_value());
    if (!definition.stack) {
        const auto found = std::find_if(places.begin(), places.end(), free);
        if (found == places.end()) {
            plan.refused = PickupRefusal::NoSlot;
        } else {
            putInto(*found);
        }
        return plan;
    }
    // A stack, holder by holder in the places' order (the character's slots, then each container's): first into that
    // holder's stacks of the same item by slot, each up to the item's stack, then what is left whole into its first free
    // slot; only what does not fit there goes on to the next holder (the pockets full, into the pack).
    std::uint32_t rest = count.value_or(0);
    for (auto group = places.begin(); group != places.end() && rest != 0;) {
        const K::EntityId holder = group->holder;
        const auto end = std::find_if(group, places.end(), [&](const HeldPlace& place) { return place.holder != holder; });
        for (auto place = group; place != end && rest != 0; ++place) {
            const HeldEntry* entry = tree.In(holder, place->slot);
            if (entry == nullptr || entry->item.definition != item.definition || !entry->count || *entry->count >= *definition.stack) continue;
            const std::uint32_t added = std::min(rest, *definition.stack - *entry->count);
            plan.effects.emplace_back(MoveCount{id, entry->id, added});
            rest -= added;
        }
        if (rest != 0) {
            if (const auto found = std::find_if(group, end, free); found != end) {
                putInto(*found);
                return plan;
            }
        }
        group = end;
    }
    if (rest == 0) return plan;
    if (plan.effects.empty()) {
        plan.refused = PickupRefusal::NoRoom;
        return plan;
    }
    plan.left = rest;
    return plan;
}

namespace {

// The refusal a place's problem is told as.
ItemRefusal RefusalOf(const PlaceProblem problem) {
    switch (problem) {
    case PlaceProblem::NoSuchSlot: return ItemRefusal::NoSuchSlot;
    case PlaceProblem::WrongKind: return ItemRefusal::WrongKind;
    case PlaceProblem::Cycle: return ItemRefusal::Cycle;
    case PlaceProblem::TooDeep: return ItemRefusal::TooDeep;
    case PlaceProblem::Taken: return ItemRefusal::SlotTaken;
    }
    GYO_UNREACHABLE();
}

} // namespace

MoveDecision PlanMove(const MoveReach& reach, const ItemOp& op) {
    MovePlan plan;
    const auto refuse = [](const ItemRefusal refusal) { return MoveDecision{refusal}; };
    const ItemTree* searched = reach.searched ? &reach.searched->tree : nullptr;
    // What the actor may do with an id: in its own tree; in the searched holder's tree, revealed to it or not; neither.
    enum class Access : std::uint8_t { Own, Revealed, Unrevealed, None };
    const auto revealedOr = [&](const K::EntityId id) {
        return id == searched->Root() || reach.searched->revealed.Has(searched->Root(), id) ? Access::Revealed : Access::Unrevealed;
    };
    const auto accessToItem = [&](const K::EntityId id) {
        if (reach.own.Find(id) != nullptr) return Access::Own;
        return searched != nullptr && searched->Find(id) != nullptr ? revealedOr(id) : Access::None;
    };
    const auto accessToHolder = [&](const K::EntityId id) {
        if (reach.own.Holds(id)) return Access::Own;
        return searched != nullptr && searched->Holds(id) ? revealedOr(id) : Access::None;
    };
    const Access item = accessToItem(op.item);
    if (item == Access::None) return NotHeld{};
    plan.from = item == Access::Own ? Reached::Own : Reached::Searched;
    const ItemTree& source = item == Access::Own ? reach.own : *searched;
    const HeldEntry& from = *source.Find(op.item);
    if (op.kind == ItemOpKind::Drop) {
        if (item == Access::Unrevealed) return refuse(ItemRefusal::NotRevealed);
        plan.effect = DetachItem{op.item};
        return plan;
    }
    const Access to = accessToHolder(op.holder);
    if (to == Access::None) return refuse(ItemRefusal::OutOfReach);
    if (item == Access::Unrevealed || to == Access::Unrevealed) return refuse(ItemRefusal::NotRevealed);
    plan.into = to == Access::Own ? Reached::Own : Reached::Searched;
    const ItemTree& into = to == Access::Own ? reach.own : *searched;
    const std::optional<PlaceProblem> problem = CheckPlace(into, Placing{from.item, op.item, source.HeightOf(op.item)}, op.holder, op.slot);
    // A taken slot may still take a merge (below); any other problem is refused at once.
    if (problem && *problem != PlaceProblem::Taken) return refuse(RefusalOf(*problem));
    if (op.kind == ItemOpKind::Split && (!from.count || op.count == 0 || op.count >= *from.count)) return refuse(ItemRefusal::BadCount);
    const HeldEntry* there = into.In(op.holder, op.slot);
    // An item in the slot not revealed to the actor is not touched (not merged onto, nor told of by SlotTaken).
    if (problem == PlaceProblem::Taken && to != Access::Own && !reach.searched->revealed.Has(into.Root(), there->id)) return refuse(ItemRefusal::NotRevealed);
    if (op.kind == ItemOpKind::Move && there == nullptr) {
        plan.effect = PlaceItem{op.item, op.holder, op.slot};
        return plan;
    }
    if (op.kind == ItemOpKind::Move && there->id == op.item) return plan;
    if (op.kind == ItemOpKind::Split && there == nullptr) {
        plan.effect = SplitNew{op.item, op.holder, op.slot, op.count, from.item};
        return plan;
    }
    // Onto another item: a stack of the same item takes what fits, up to the item's stack.
    const bool merges = there->id != op.item && there->item.definition == from.item.definition && there->count && from.count;
    if (!merges) return refuse(ItemRefusal::SlotTaken);
    const std::uint32_t count = op.kind == ItemOpKind::Move ? *from.count : op.count;
    // Both stacks are of one item the rules know: it stacks (merges said so).
    const std::uint32_t most = *into.DefinitionOf(there->item)->stack;
    const std::uint32_t added = std::min(count, most - std::min(most, *there->count));
    if (added == 0) return refuse(ItemRefusal::SlotTaken);
    plan.effect = MoveCount{op.item, there->id, added};
    plan.left = count - added;
    return plan;
}

std::vector<K::EntityId> ApplyToTree(const MovePlan& plan, ItemTree& from, ItemTree& into, const K::EntityId made) {
    std::vector<K::EntityId> joined;
    std::visit(EachEffect{[](const std::monostate&) {},
                          [&](const PlaceItem& place) {
                              if (&from == &into) {
                                  into.Move(place.item, place.holder, place.slot);
                                  return;
                              }
                              std::vector<HeldEntry> moved = from.Take(place.item);
                              for (const HeldEntry& entry : moved) joined.push_back(entry.id);
                              into.Graft(std::move(moved), place.holder, place.slot);
                          },
                          [&](const MoveCount& count) {
                              into.SetCount(count.onto, *into.Find(count.onto)->count + count.count);
                              const std::uint32_t left = *from.Find(count.from)->count - count.count;
                              from.SetCount(count.from, left);
                              if (left == 0) from.Take(count.from);
                          },
                          [&](const SplitNew& split) {
                              from.SetCount(split.from, *from.Find(split.from)->count - split.count);
                              into.Add(HeldEntry{made, split.slot, split.item, split.count, split.holder});
                              joined.push_back(made);
                          },
                          [&](const DetachItem& detach) { from.Take(detach.item); }},
               plan.effect);
    return joined;
}

} // namespace object_fps_pvp::world
