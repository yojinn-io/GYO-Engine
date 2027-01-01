#include "object_fps_pvp/world/ItemPlans.hpp"

#include "object_fps_pvp/world/Search.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <variant>

namespace object_fps_pvp::world {

namespace {

// CheckPlace, whatever is in the slot.
std::optional<PlaceProblem> CheckFits(const ItemTree& into, const Placing& what, const K::EntityId holder, const std::uint32_t slot) {
    const std::span<const sim::EquipmentSlot> slots = into.AllSlotsOf(holder);
    if (slot == 0 || slot > slots.size()) return PlaceProblem::NoSuchSlot;
    const sim::ItemDefinition* definition = into.DefinitionOf(what.item);
    if (definition == nullptr || !sim::GoesIn(*definition, slots[slot - 1])) return PlaceProblem::WrongKind;
    if (what.id && (holder == *what.id || into.Within(holder, *what.id))) return PlaceProblem::Cycle;
    if (into.DepthOf(holder) + what.height > kMaxCarriedDepth) return PlaceProblem::TooDeep;
    return std::nullopt;
}

} // namespace

std::uint32_t StackTakes(const sim::ItemDefinition& definition, const std::uint32_t there, const std::uint32_t count) {
    const std::uint32_t most = definition.stack.value_or(0);
    return std::min(count, most - std::min(most, there));
}

std::optional<PlaceProblem> CheckPlace(const ItemTree& into, const Placing& what, const K::EntityId holder, const std::uint32_t slot) {
    if (const std::optional<PlaceProblem> problem = CheckFits(into, what, holder, slot)) return problem;
    const HeldEntry* there = into.In(holder, slot);
    if (there != nullptr && (!what.id || there->id != *what.id)) return PlaceProblem::Taken;
    return std::nullopt;
}

HolderTakes TakenBy(const ItemTree& into, const Placing& what, const std::optional<std::uint32_t> count, const K::EntityId holder, const Revealed* revealed) {
    HolderTakes takes;
    const std::size_t slots = into.AllSlotsOf(holder).size();
    std::uint32_t rest = count.value_or(0);
    for (std::uint32_t slot = 1; slot <= slots && rest != 0; ++slot) {
        const HeldEntry* there = into.In(holder, slot);
        if (there == nullptr || there->item.definition != what.item.definition || !there->count) continue;
        if (revealed != nullptr && !revealed->Has(into.Root(), there->id)) continue;
        const std::uint32_t added = StackTakes(*into.DefinitionOf(there->item), *there->count, rest);
        if (added == 0) continue;
        takes.onto.push_back({there->id, added});
        rest -= added;
    }
    if (count && rest == 0) return takes;
    PlaceProblem problem = PlaceProblem::NoSuchSlot;
    for (std::uint32_t slot = 1; slot <= slots; ++slot) {
        const std::optional<PlaceProblem> here = CheckPlace(into, what, holder, slot);
        if (!here) {
            takes.slot = slot;
            return takes;
        }
        problem = std::max(problem, *here);
    }
    takes.left = rest;
    if (takes.onto.empty()) takes.problem = problem;
    return takes;
}

PickupPlan PlanPickup(const ItemTree& tree, const K::EntityId id, const Item& item, const std::optional<std::uint32_t> count,
                      const std::uint32_t height) {
    PickupPlan plan;
    // An item picked up is one the rules know (it lies on the ground, or a merchant or the stash found it by its id).
    const sim::ItemDefinition& definition = *tree.DefinitionOf(item);
    const std::vector<HeldPlace> places = tree.Places();
    const Placing what{item, std::nullopt, height};
    const auto free = [&](const HeldPlace& place) { return !CheckPlace(tree, what, place.holder, place.slot); };
    // An item that stacks has its count (every stackable item is made with a Stack): a caller without one is wrong.
    GYO_ASSERT(!definition.stack || count.has_value());
    if (!definition.stack) {
        const auto slotOf = [&](const HeldPlace& place) { return &tree.SlotsOf(place.holder)[place.slot - 1]; };
        auto found = std::find_if(places.begin(), places.end(), [&](const HeldPlace& place) { return HoldsIn(tree.Rules(), definition, slotOf(place)) && free(place); });
        if (found == places.end()) found = std::find_if(places.begin(), places.end(), free);
        if (found == places.end()) {
            plan.refused = PickupRefusal::NoSlot;
        } else {
            plan.effects.emplace_back(PlaceItem{id, found->holder, found->slot});
        }
        return plan;
    }
    // A stack, holder by holder in the places' order (the character's slots, then each container's): only what one does not
    // take goes on to the next (the pockets full, into the pack).
    std::uint32_t rest = count.value_or(0);
    for (auto group = places.begin(); group != places.end() && rest != 0;) {
        const K::EntityId holder = group->holder;
        const HolderTakes takes = TakenBy(tree, what, rest, holder);
        for (const HolderTakes::Onto& onto : takes.onto) plan.effects.emplace_back(MoveCount{id, onto.stack, onto.count});
        if (takes.slot != 0) {
            plan.effects.emplace_back(PlaceItem{id, holder, takes.slot});
            return plan;
        }
        rest = takes.left;
        group = std::find_if(group, places.end(), [&](const HeldPlace& place) { return place.holder != holder; });
    }
    if (rest == 0) return plan;
    if (plan.effects.empty()) {
        plan.refused = PickupRefusal::NoRoom;
        return plan;
    }
    plan.left = rest;
    return plan;
}

std::optional<PlaceItem> PlanRefill(const ItemTree& tree, const std::uint32_t slot, const std::uint32_t definition) {
    if (tree.In(tree.Root(), slot) != nullptr) return std::nullopt;
    const std::vector<const HeldEntry*> items = tree.InPlaceOrder();
    const auto next = std::find_if(items.begin(), items.end(), [&](const HeldEntry* entry) { return entry->item.definition == definition; });
    if (next == items.end()) return std::nullopt;
    const HeldEntry& entry = **next;
    if (CheckPlace(tree, Placing{entry.item, entry.id, tree.HeightOf(entry.id)}, tree.Root(), slot)) return std::nullopt;
    return PlaceItem{entry.id, tree.Root(), slot};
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
    GYO_ASSERT(op.kind != ItemOpKind::Use && "a use moves nothing: JudgeUse says whether it begins");
    GYO_ASSERT(!CrossesTheWorld(op.kind) && "no move inside the World");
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
        plan.effects = {DetachItem{op.item}};
        return plan;
    }
    const Access to = accessToHolder(op.holder);
    if (to == Access::None) return refuse(ItemRefusal::OutOfReach);
    if (item == Access::Unrevealed || to == Access::Unrevealed) return refuse(ItemRefusal::NotRevealed);
    plan.into = to == Access::Own ? Reached::Own : Reached::Searched;
    const ItemTree& into = to == Access::Own ? reach.own : *searched;
    const Placing what{from.item, op.item, source.HeightOf(op.item)};
    const bool divides = from.count && op.count != 0 && op.count < *from.count;
    if (op.kind == ItemOpKind::Stow) {
        // Into a container by its name, never a tree's own slots: which of those would be another rule.
        if (op.holder == into.Root()) return refuse(ItemRefusal::NoSuchSlot);
        if (op.count != 0 && !divides) return refuse(ItemRefusal::BadCount);
        if (from.in == op.holder) return plan;
        const std::optional<std::uint32_t> count = op.count != 0 ? std::optional(op.count) : from.count;
        const HolderTakes takes = TakenBy(into, what, count, op.holder, to == Access::Own ? nullptr : &reach.searched->revealed);
        if (takes.problem) return refuse(RefusalOf(*takes.problem));
        std::uint32_t rest = op.count;
        for (const HolderTakes::Onto& onto : takes.onto) {
            plan.effects.emplace_back(MoveCount{op.item, onto.stack, onto.count});
            rest -= onto.count;
        }
        if (takes.slot != 0 && op.count != 0) {
            plan.effects.emplace_back(SplitNew{op.item, op.holder, takes.slot, rest, from.item});
        } else if (takes.slot != 0) {
            plan.effects.emplace_back(PlaceItem{op.item, op.holder, takes.slot});
        }
        plan.left = takes.left;
        return plan;
    }
    const std::optional<PlaceProblem> problem = CheckPlace(into, what, op.holder, op.slot);
    // A taken slot may still take a merge (below); any other problem is refused at once.
    if (problem && *problem != PlaceProblem::Taken) return refuse(RefusalOf(*problem));
    if (op.kind == ItemOpKind::Split && !divides) return refuse(ItemRefusal::BadCount);
    const HeldEntry* there = into.In(op.holder, op.slot);
    // An item in the slot not revealed to the actor is not touched (not merged onto, nor told of by SlotTaken).
    if (problem == PlaceProblem::Taken && to != Access::Own && !reach.searched->revealed.Has(into.Root(), there->id)) return refuse(ItemRefusal::NotRevealed);
    if (op.kind == ItemOpKind::Move && there == nullptr) {
        plan.effects = {PlaceItem{op.item, op.holder, op.slot}};
        return plan;
    }
    if (op.kind == ItemOpKind::Move && there->id == op.item) return plan;
    if (op.kind == ItemOpKind::Split && there == nullptr) {
        plan.effects = {SplitNew{op.item, op.holder, op.slot, op.count, from.item}};
        return plan;
    }
    // Onto another item: a stack of the same item takes what fits, up to the item's stack.
    const bool merges = there->id != op.item && there->item.definition == from.item.definition && there->count && from.count;
    if (merges) {
        const std::uint32_t count = op.kind == ItemOpKind::Move ? *from.count : op.count;
        const std::uint32_t added = StackTakes(*into.DefinitionOf(there->item), *there->count, count);
        if (added != 0) {
            plan.effects = {MoveCount{op.item, there->id, added}};
            plan.left = count - added;
            return plan;
        }
    }
    // Nothing of it goes onto that item: moved whole, the two change places when that one goes where this one was, which
    // is a move into that holder as any other: not into one the actor has not been shown.
    const Placing back{there->item, there->id, into.HeightOf(there->id)};
    if (op.kind == ItemOpKind::Move && accessToHolder(from.in) == Access::Unrevealed) return refuse(ItemRefusal::NotRevealed);
    if (op.kind != ItemOpKind::Move) return refuse(ItemRefusal::SlotTaken);
    // What is worn is not changed for another holder's, whichever of the two is dragged (the user's 2026-12-23): one puts
    // one's own down first.
    const auto worn = [](const ItemTree& tree, const K::EntityId holder, const std::uint32_t slot) {
        const std::span<const sim::EquipmentSlot> slots = tree.SlotsOf(holder);
        return slot != 0 && slot <= slots.size() && slots[slot - 1].wear;
    };
    if (plan.from != plan.into && (worn(source, from.in, from.slot) || worn(into, op.holder, op.slot))) return refuse(ItemRefusal::SlotTaken);
    if (CheckFits(source, back, from.in, from.slot)) return refuse(ItemRefusal::SlotTaken);
    plan.effects = {SwapItems{op.item, there->id}};
    return plan;
}

std::variant<ItemRefusal, BringPlan> PlanBring(const ItemTree& tree, const Placing& what, const std::optional<std::uint32_t> count, const ItemOp& op) {
    BringPlan plan;
    if (op.holder == 0) {
        const PickupPlan picked = PlanPickup(tree, 0, what.item, count, what.height);
        if (picked.refused) return ItemRefusal::SlotTaken;
        for (const MoveEffect& effect : picked.effects) {
            if (const MoveCount* onto = std::get_if<MoveCount>(&effect)) plan.onto.push_back({onto->onto, onto->count});
            if (const PlaceItem* place = std::get_if<PlaceItem>(&effect)) plan.place = ItemIn{place->holder, place->slot};
        }
        plan.left = picked.left;
        return plan;
    }
    if (!tree.Holds(op.holder)) return ItemRefusal::OutOfReach;
    if (op.slot == 0) {
        // As a Stow: into a container by its name, never the tree's own slots.
        if (op.holder == tree.Root()) return ItemRefusal::NoSuchSlot;
        HolderTakes takes = TakenBy(tree, what, count, op.holder);
        if (takes.problem) return RefusalOf(*takes.problem);
        plan.onto = std::move(takes.onto);
        if (takes.slot != 0) plan.place = ItemIn{op.holder, takes.slot};
        plan.left = takes.left;
        return plan;
    }
    const std::optional<PlaceProblem> problem = CheckPlace(tree, what, op.holder, op.slot);
    if (problem && *problem != PlaceProblem::Taken) return RefusalOf(*problem);
    if (problem) {
        const HeldEntry& there = *tree.In(op.holder, op.slot);
        const sim::ItemDefinition& definition = *tree.DefinitionOf(there.item);
        const bool merges = there.item.definition == what.item.definition && there.count && count;
        if (const std::uint32_t added = merges ? StackTakes(definition, *there.count, *count) : 0; added != 0) {
            plan.onto = {{there.id, added}};
            plan.left = *count - added;
            return plan;
        }
        if (!CanPutAway(tree.Rules(), definition, tree.HeightOf(there.id) == 1)) return ItemRefusal::NotEmpty;
        plan.out = there.id;
    }
    plan.place = ItemIn{op.holder, op.slot};
    return plan;
}

std::optional<Brought> CheckBrought(const GameRules& rules, const CarriedItem& item) {
    std::optional<CarriedPlan> plan = PlanBrought(rules, item);
    if (!plan) return std::nullopt;
    const PlannedItem& top = plan->items.front();
    const Placing what{top.item, std::nullopt, static_cast<std::uint32_t>(CarriedHeight(std::span(&item, 1)))};
    const std::optional<std::uint32_t> count = top.stack ? std::optional(top.stack->count) : std::nullopt;
    return Brought{std::move(*plan), what, count};
}

CarriedPlan Placed(const Brought& brought, const BringPlan& bring) {
    CarriedPlan plan = brought.plan;
    PlannedItem& top = plan.items.front();
    top.slot = bring.place->slot;
    for (const HolderTakes::Onto& onto : bring.onto) top.stack->count -= onto.count;
    return plan;
}

std::vector<HeldEntry> EntriesOf(const CarriedPlan& plan, const std::span<const K::EntityId> ids, const K::EntityId holder) {
    std::vector<HeldEntry> entries;
    entries.reserve(plan.items.size());
    for (std::size_t i = 0; i < plan.items.size(); ++i) {
        const PlannedItem& item = plan.items[i];
        entries.push_back(HeldEntry{ids[i], item.slot, item.item, item.stack ? std::optional(item.stack->count) : std::nullopt, item.parent ? ids[*item.parent] : holder});
    }
    return entries;
}

std::optional<PartsRefused> JudgeParts(const ItemTree& own, const std::span<const ItemPart> parts) {
    for (auto part = parts.begin(); part != parts.end(); ++part) {
        const HeldEntry* entry = own.Find(part->item);
        if (entry == nullptr) return NotHeld{};
        // Named before, by itself or in what holds it: it is gone by then.
        if (std::any_of(parts.begin(), part, [&](const ItemPart& before) { return before.item == part->item || own.Within(before.item, part->item) || own.Within(part->item, before.item); })) {
            return ItemRefusal::Gone;
        }
        if (part->count != 0 && (!entry->count || part->count > *entry->count)) return ItemRefusal::BadCount;
        if (!CanPutAway(own.Rules(), *own.DefinitionOf(entry->item), own.HeightOf(part->item) == 1)) return ItemRefusal::NotEmpty;
    }
    return std::nullopt;
}

std::optional<std::uint32_t> SomeOf(const HeldEntry& entry, const ItemPart& part) {
    return part.count != 0 && part.count < *entry.count ? std::optional(part.count) : std::nullopt;
}

TradeDecision PlanTrade(const ItemTree& own, const std::span<const ItemPart> parts, const std::span<const CarriedItem> brought) {
    if (brought.empty()) return ItemRefusal::BadItem;
    if (const std::optional<PartsRefused> refused = JudgeParts(own, parts)) return std::visit([](const auto why) { return TradeDecision{why}; }, *refused);
    TradePlan trade{{}, own, {}};
    ItemTree& trial = trade.after;
    for (const ItemPart& part : parts) {
        const HeldEntry& entry = *trial.Find(part.item);
        if (const auto some = SomeOf(entry, part)) {
            trial.SetCount(part.item, *entry.count - *some);
        } else {
            trial.Take(part.item);
        }
    }
    K::EntityId id = std::numeric_limits<K::EntityId>::max();  // those no item has
    for (const CarriedItem& item : brought) {
        std::optional<Brought> checked = CheckBrought(own.Rules(), item);
        if (!checked) return ItemRefusal::BadItem;
        std::variant<ItemRefusal, BringPlan> decision = PlanBring(trial, checked->what, checked->count, {});
        if (const ItemRefusal* refused = std::get_if<ItemRefusal>(&decision)) return *refused;
        BringPlan& plan = std::get<BringPlan>(decision);
        if (plan.left != 0) return ItemRefusal::SlotTaken;
        for (const HolderTakes::Onto& onto : plan.onto) trial.SetCount(onto.stack, *trial.Find(onto.stack)->count + onto.count);
        if (plan.place) {
            std::vector<K::EntityId> ids(checked->plan.items.size());
            for (K::EntityId& each : ids) each = id--;
            trial.Graft(EntriesOf(Placed(*checked, plan), ids, plan.place->holder), plan.place->holder, plan.place->slot);
        }
        trade.brought.push_back(std::move(*checked));
        trade.places.push_back(std::move(plan));
    }
    return trade;
}

} // namespace object_fps_pvp::world
