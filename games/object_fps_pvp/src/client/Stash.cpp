#include "object_fps_pvp/client/Stash.hpp"

#include "object_fps_pvp/client/CarriedPlacer.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace PW = object_fps_pvp::world;

const char* ToString(const StashRefusalCode code) noexcept {
    switch (code) {
    case StashRefusalCode::NoEntry: return "NoEntry";
    case StashRefusalCode::UnknownItem: return "UnknownItem";
    case StashRefusalCode::BadState: return "BadState";
    case StashRefusalCode::NoSlot: return "NoSlot";
    case StashRefusalCode::NoRoom: return "NoRoom";
    case StashRefusalCode::NoSuchSlot: return "NoSuchSlot";
    case StashRefusalCode::WrongKind: return "WrongKind";
    case StashRefusalCode::Cycle: return "Cycle";
    case StashRefusalCode::TooDeep: return "TooDeep";
    case StashRefusalCode::SlotTaken: return "SlotTaken";
    case StashRefusalCode::NotEmpty: return "NotEmpty";
    case StashRefusalCode::Unsettled: return "Unsettled";
    }
    return "Unknown";
}

namespace {

StashMove Refused(const PlayerSave& save, const StashRefusalCode code, StashedItem item = {}, std::string detail = {}) {
    StashMove move;
    move.refused = StashRefusal{code, std::move(detail)};
    move.save = save;
    move.item = std::move(item);
    return move;
}

StashRefusalCode RefusalOf(const PW::PickupRefusal refusal) {
    switch (refusal) {
    case PW::PickupRefusal::NoSlot: return StashRefusalCode::NoSlot;
    case PW::PickupRefusal::NoRoom: return StashRefusalCode::NoRoom;
    }
    return StashRefusalCode::NoRoom;
}

StashRefusalCode RefusalOf(const PW::PlaceProblem problem) {
    switch (problem) {
    case PW::PlaceProblem::NoSuchSlot: return StashRefusalCode::NoSuchSlot;
    case PW::PlaceProblem::WrongKind: return StashRefusalCode::WrongKind;
    // Not from the stash (its item is in no carried tree); as the World's request, no place for it.
    case PW::PlaceProblem::Cycle: return StashRefusalCode::Cycle;
    case PW::PlaceProblem::TooDeep: return StashRefusalCode::TooDeep;
    case PW::PlaceProblem::Taken: return StashRefusalCode::SlotTaken;
    }
    return StashRefusalCode::NoSuchSlot;
}

// Of a move from one carried slot to another (CarriedPlacer::Move). The last ones are the World's alone: a player's state,
// its reach, its hands, a search and a count asked, which a save has none of; NotEmpty no move is refused with.
StashRefusalCode RefusalOf(const PW::ItemRefusal refusal) {
    switch (refusal) {
    case PW::ItemRefusal::Gone: return StashRefusalCode::NoEntry;
    case PW::ItemRefusal::NoSuchSlot: return StashRefusalCode::NoSuchSlot;
    case PW::ItemRefusal::WrongKind: return StashRefusalCode::WrongKind;
    case PW::ItemRefusal::Cycle: return StashRefusalCode::Cycle;
    case PW::ItemRefusal::TooDeep: return StashRefusalCode::TooDeep;
    case PW::ItemRefusal::SlotTaken: return StashRefusalCode::SlotTaken;
    case PW::ItemRefusal::NoPlayer:
    case PW::ItemRefusal::NotPlaying:
    case PW::ItemRefusal::NotAlive:
    case PW::ItemRefusal::OutOfReach:
    case PW::ItemRefusal::BadCount:
    case PW::ItemRefusal::NotEmpty:
    case PW::ItemRefusal::NotRevealed:
    case PW::ItemRefusal::WornFromSave:
    case PW::ItemRefusal::NotAllowedHere:
    case PW::ItemRefusal::HandsBusy:
    case PW::ItemRefusal::UseDoesNothing:
    case PW::ItemRefusal::OtherLeg:
    case PW::ItemRefusal::BadItem: break;
    }
    GYO_UNREACHABLE();
}

// Whether a carried item goes into the stash as it is: one that can be worn goes empty.
bool Stashable(const PW::GameRules& rules, const PW::CarriedItem& item) {
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, item.item);
    return item.contents.empty() || !definition || PW::CanPutAway(rules, rules.items[*definition], false);
}

using TakeError = Base::Error<StashRefusalCode>;

// The stash's item at index as it would come out: its definition, or why it does not.
Base::Result<std::uint32_t, TakeError> Takeable(const PW::GameRules& rules, const PlayerSave& save, const std::size_t index) {
    const auto refused = [](const StashRefusalCode code, std::string reason = {}) {
        return Base::Err(TakeError::Make(code, "a stashed item does not come out", std::move(reason)));
    };
    if (index >= save.stash.size()) return refused(StashRefusalCode::NoEntry);
    const StashedItem& stashed = save.stash[index];
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, stashed.item);
    if (!definition) return refused(StashRefusalCode::UnknownItem);
    std::string reason;
    if (!PW::PlanInstance(rules, *definition, stashed.rounds, stashed.count, reason)) {
        return refused(StashRefusalCode::BadState, std::move(reason));
    }
    if (!stashed.contents.empty() && rules.items[*definition].container.empty()) {
        return refused(StashRefusalCode::BadState, "contents for an item that is not a container");
    }
    return *definition;
}

// The move that error refuses, about the stash's item at index (if there is one).
StashMove NotTaken(const PlayerSave& save, const std::size_t index, const TakeError& error) {
    return Refused(save, error.code, index < save.stash.size() ? save.stash[index] : StashedItem{}, error.detail);
}

// The carried list a path's last index is in (the path's item is (*list)[path.back()]); none: no item there.
std::vector<PW::CarriedItem>* ListAt(std::vector<PW::CarriedItem>& carried, const std::span<const std::size_t> path) {
    if (path.empty()) return nullptr;
    std::vector<PW::CarriedItem>* list = &carried;
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
        if (path[i] >= list->size()) return nullptr;
        list = &(*list)[path[i]].contents;
    }
    return path.back() < list->size() ? list : nullptr;
}

// The carried item at path taken out of the list (none: no item there).
std::optional<PW::CarriedItem> TakeCarried(std::vector<PW::CarriedItem>& carried, const std::span<const std::size_t> path) {
    std::vector<PW::CarriedItem>* list = ListAt(carried, path);
    if (list == nullptr) return std::nullopt;
    PW::CarriedItem taken = std::move((*list)[path.back()]);
    list->erase(list->begin() + static_cast<std::ptrdiff_t>(path.back()));
    return taken;
}

// The move done to the save at path: written once when it was not refused.
Base::Result<StashMove, SaveFailure> MoveInSave(const std::string& path, const std::function<StashMove(const PlayerSave&)>& move) {
    StashMove moved;
    auto written = RewriteSaveIf(path, [&](PlayerSave& save) {
        moved = Unsettled(save) ? Refused(save, StashRefusalCode::Unsettled) : move(save);
        if (moved.refused) return false;
        save = moved.save;
        return true;
    });
    if (!written) return Base::Err(std::move(written).error());
    return moved;
}

// The move, unless what it moved is another item than the one shown (the save was written by something else since).
StashMove OfShown(const PlayerSave& save, StashMove move, const std::string_view shown) {
    if (!move.refused && move.item.item != shown) return Refused(save, StashRefusalCode::NoEntry);
    return move;
}

} // namespace

StashMove PutAway(const PW::GameRules& rules, const PlayerSave& save, const std::size_t index) {
    return PutAway(rules, save, std::span<const std::size_t>(&index, 1));
}

StashMove PutAway(const PW::GameRules& rules, const PlayerSave& save, const std::span<const std::size_t> item) {
    StashMove move;
    move.save = save;
    const std::optional<PW::CarriedItem> taken = TakeCarried(move.save.body.items, item);
    if (!taken) return Refused(save, StashRefusalCode::NoEntry);
    if (!Stashable(rules, *taken)) return Refused(save, StashRefusalCode::NotEmpty, StashedItem{taken->item, taken->rounds, taken->count, taken->contents});
    AddToStash(move.save, *taken);
    move.item = move.save.stash.back();
    return move;
}

StashMove MoveCarried(const PW::GameRules& rules, const PlayerSave& save, const std::span<const std::size_t> item,
                      const std::span<const std::size_t> holder, const std::optional<std::string_view> slot) {
    std::vector<PW::CarriedItem> carried = save.body.items;
    const std::optional<PW::CarriedItem> taken = TakeCarried(carried, item);
    if (!taken) return Refused(save, StashRefusalCode::NoEntry);
    const StashedItem moved{taken->item, taken->rounds, taken->count, taken->contents};
    if (!PW::FindItem(rules, taken->item)) return Refused(save, StashRefusalCode::UnknownItem, moved);
    CarriedPlacer placer(rules, save.body.items);
    const MovedItem done = placer.Move(item, holder, slot);
    if (done.refused) return Refused(save, RefusalOf(*done.refused), moved);
    StashMove move;
    move.save = save;
    move.save.body.items = placer.Carried();
    move.item = moved;
    move.item.count -= done.left;
    move.slots = done.slots;
    move.left = done.left;
    return move;
}

StashMove TakeOut(const PW::GameRules& rules, const PlayerSave& save, const std::size_t index) {
    auto takeable = Takeable(rules, save, index);
    if (!takeable) return NotTaken(save, index, takeable.error());
    const std::uint32_t definition = *takeable;
    const StashedItem& stashed = save.stash[index];
    CarriedPlacer placer(rules, save.body.items);
    PlacedItem placed = placer.Place(PW::PickupContent{definition, stashed.rounds, stashed.count}, stashed.contents);
    if (placed.refused) return Refused(save, RefusalOf(*placed.refused), stashed);
    StashMove move;
    move.save = save;
    move.save.body.items = placer.Carried();
    move.item = StashedItem{stashed.item, stashed.rounds, stashed.count - placed.left, stashed.contents};
    if (placed.left == 0) {
        move.save.stash.erase(move.save.stash.begin() + static_cast<std::ptrdiff_t>(index));
    } else {
        move.save.stash[index].count = placed.left;
    }
    move.slots = std::move(placed.slots);
    move.left = placed.left;
    return move;
}

StashMove TakeOutTo(const PW::GameRules& rules, const PlayerSave& save, const std::size_t index, const std::span<const std::size_t> holder,
                    const std::optional<std::string_view> slot) {
    auto takeable = Takeable(rules, save, index);
    if (!takeable) return NotTaken(save, index, takeable.error());
    const StashedItem& stashed = save.stash[index];
    StashMove move;
    move.save = save;
    move.save.stash.erase(move.save.stash.begin() + static_cast<std::ptrdiff_t>(index));
    const auto stashAt = move.save.stash.begin() + static_cast<std::ptrdiff_t>(index);
    const CarriedPlacer before(rules, save.body.items);
    if (const std::span<const std::size_t> path = before.PathOf(slot ? before.InSlot(holder, *slot) : 0); !path.empty()) {
        PW::CarriedItem& there = (*ListAt(move.save.body.items, path))[path.back()];
        const std::uint32_t added = there.item == stashed.item ? PW::StackTakes(rules.items[*takeable], there.count, stashed.count) : 0;
        if (added != 0) {
            // A stack there takes what fits.
            there.count += added;
            move.left = stashed.count - added;
            if (move.left != 0) move.save.stash.insert(stashAt, stashed)->count = move.left;
            move.item = StashedItem{stashed.item, 0, added, {}};
            move.slots.emplace_back(*slot);
            return move;
        }
        // Another item there goes into the stash, where this one was.
        const PW::CarriedItem out = *TakeCarried(move.save.body.items, path);
        if (!Stashable(rules, out)) return Refused(save, StashRefusalCode::NotEmpty, stashed);
        move.save.stash.insert(stashAt, StashedItem{out.item, out.rounds, out.count, out.contents});
    }
    CarriedPlacer placer(rules, move.save.body.items);
    PlacedIn placed = placer.PlaceIn(PW::PickupContent{*takeable, stashed.rounds, stashed.count}, stashed.contents, holder, slot);
    if (placed.problem) return Refused(save, RefusalOf(*placed.problem), stashed);
    move.save.body.items = placer.Carried();
    move.item = stashed;
    move.slots = std::move(placed.slots);
    move.left = placed.left;
    if (move.left != 0) {
        // Only into a container's room, not a slot: nothing was put in its place above.
        move.save.stash.insert(stashAt, stashed)->count = move.left;
        move.item.count -= move.left;
    }
    return move;
}

Base::Result<StashMove, SaveFailure> PutAwayInSave(const std::string& path, const PW::GameRules& rules, const std::size_t index) {
    return MoveInSave(path, [&](const PlayerSave& save) { return PutAway(rules, save, index); });
}

Base::Result<StashMove, SaveFailure> PutAwayInSave(const std::string& path, const PW::GameRules& rules, const std::span<const std::size_t> item,
                                                   const std::string_view shown) {
    return MoveInSave(path, [&](const PlayerSave& save) { return OfShown(save, PutAway(rules, save, item), shown); });
}

Base::Result<StashMove, SaveFailure> MoveCarriedInSave(const std::string& path, const PW::GameRules& rules, const std::span<const std::size_t> item,
                                                       const std::span<const std::size_t> holder, const std::optional<std::string_view> slot,
                                                       const std::string_view shown) {
    return MoveInSave(path, [&](const PlayerSave& save) { return OfShown(save, MoveCarried(rules, save, item, holder, slot), shown); });
}

Base::Result<StashMove, SaveFailure> TakeOutOfSave(const std::string& path, const PW::GameRules& rules, const std::size_t index) {
    return MoveInSave(path, [&](const PlayerSave& save) { return TakeOut(rules, save, index); });
}

Base::Result<StashMove, SaveFailure> TakeOutToSave(const std::string& path, const PW::GameRules& rules, const std::size_t index,
                                                   const std::span<const std::size_t> holder, const std::optional<std::string_view> slot,
                                                   const std::string_view shown) {
    return MoveInSave(path, [&](const PlayerSave& save) { return OfShown(save, TakeOutTo(rules, save, index, holder, slot), shown); });
}

} // namespace object_fps_pvp::client
