#include "object_fps_pvp/client/Stash.hpp"

#include "object_fps_pvp/client/CarriedPlacer.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>
#include <variant>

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

// The stash's item at index as it would come out: its definition (refused: why not).
std::variant<std::uint32_t, StashMove> Takeable(const PW::GameRules& rules, const PlayerSave& save, const std::size_t index) {
    if (index >= save.stash.size()) return Refused(save, StashRefusalCode::NoEntry);
    const StashedItem& stashed = save.stash[index];
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, stashed.item);
    if (!definition) return Refused(save, StashRefusalCode::UnknownItem, stashed);
    std::string reason;
    if (!PW::PlanInstance(rules, *definition, stashed.rounds, stashed.count, reason)) {
        return Refused(save, StashRefusalCode::BadState, stashed, std::move(reason));
    }
    if (!stashed.contents.empty() && rules.items[*definition].container.empty()) {
        return Refused(save, StashRefusalCode::BadState, stashed, "contents for an item that is not a container");
    }
    return *definition;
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
        moved = move(save);
        if (moved.refused) return false;
        save = moved.save;
        return true;
    });
    if (!written) return Base::Err(std::move(written).error());
    return moved;
}

} // namespace

StashMove PutAway(const PlayerSave& save, const std::size_t index) { return PutAway(save, std::span<const std::size_t>(&index, 1)); }

StashMove PutAway(const PlayerSave& save, const std::span<const std::size_t> item) {
    StashMove move;
    move.save = save;
    const std::optional<PW::CarriedItem> taken = TakeCarried(move.save.carried, item);
    if (!taken) return Refused(save, StashRefusalCode::NoEntry);
    AddToStash(move.save, *taken);
    move.item = move.save.stash.back();
    return move;
}

StashMove MoveCarried(const PW::GameRules& rules, const PlayerSave& save, const std::span<const std::size_t> item,
                      const std::span<const std::size_t> holder, const std::string_view slot) {
    StashMove move;
    move.save = save;
    const std::optional<PW::CarriedItem> taken = TakeCarried(move.save.carried, item);
    if (!taken) return Refused(save, StashRefusalCode::NoEntry);
    const StashedItem moved{taken->item, taken->rounds, taken->count, taken->contents};
    // Into itself, or into what is inside it.
    if (holder.size() >= item.size() && std::equal(item.begin(), item.end(), holder.begin())) {
        return Refused(save, StashRefusalCode::Cycle, moved);
    }
    // The holder's indices once the item has left its list: one less where it came after the item in that list.
    std::vector<std::size_t> into(holder.begin(), holder.end());
    const std::size_t depth = item.size() - 1;
    if (into.size() > depth && std::equal(item.begin(), item.begin() + static_cast<std::ptrdiff_t>(depth), into.begin()) &&
        into[depth] > item[depth]) {
        --into[depth];
    }
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, taken->item);
    if (!definition) return Refused(save, StashRefusalCode::UnknownItem, moved);
    CarriedPlacer placer(rules, move.save.carried);
    const std::optional<PW::PlaceProblem> problem =
        placer.PlaceIn(PW::PickupContent{*definition, taken->rounds, taken->count}, taken->contents, into, slot);
    if (problem) return Refused(save, RefusalOf(*problem), moved);
    move.save.carried = placer.Carried();
    move.item = moved;
    move.slots.emplace_back(slot);
    return move;
}

StashMove TakeOut(const PW::GameRules& rules, const PlayerSave& save, const std::size_t index) {
    std::variant<std::uint32_t, StashMove> takeable = Takeable(rules, save, index);
    if (StashMove* refused = std::get_if<StashMove>(&takeable)) return std::move(*refused);
    const std::uint32_t definition = std::get<std::uint32_t>(takeable);
    const StashedItem& stashed = save.stash[index];
    CarriedPlacer placer(rules, save.carried);
    PlacedItem placed = placer.Place(PW::PickupContent{definition, stashed.rounds, stashed.count}, stashed.contents);
    if (placed.refused) return Refused(save, RefusalOf(*placed.refused), stashed);
    StashMove move;
    move.save = save;
    move.save.carried = placer.Carried();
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
                    const std::string_view slot) {
    std::variant<std::uint32_t, StashMove> takeable = Takeable(rules, save, index);
    if (StashMove* refused = std::get_if<StashMove>(&takeable)) return std::move(*refused);
    const StashedItem& stashed = save.stash[index];
    CarriedPlacer placer(rules, save.carried);
    const std::optional<PW::PlaceProblem> problem =
        placer.PlaceIn(PW::PickupContent{std::get<std::uint32_t>(takeable), stashed.rounds, stashed.count}, stashed.contents, holder, slot);
    if (problem) return Refused(save, RefusalOf(*problem), stashed);
    StashMove move;
    move.save = save;
    move.save.carried = placer.Carried();
    move.item = stashed;
    move.save.stash.erase(move.save.stash.begin() + static_cast<std::ptrdiff_t>(index));
    move.slots.emplace_back(slot);
    return move;
}

Base::Result<StashMove, SaveFailure> PutAwayInSave(const std::string& path, const std::size_t index) {
    return MoveInSave(path, [&](const PlayerSave& save) { return PutAway(save, index); });
}

Base::Result<StashMove, SaveFailure> PutAwayInSave(const std::string& path, const std::span<const std::size_t> item) {
    return MoveInSave(path, [&](const PlayerSave& save) { return PutAway(save, item); });
}

Base::Result<StashMove, SaveFailure> MoveCarriedInSave(const std::string& path, const PW::GameRules& rules, const std::span<const std::size_t> item,
                                                       const std::span<const std::size_t> holder, const std::string_view slot) {
    return MoveInSave(path, [&](const PlayerSave& save) { return MoveCarried(rules, save, item, holder, slot); });
}

Base::Result<StashMove, SaveFailure> TakeOutOfSave(const std::string& path, const PW::GameRules& rules, const std::size_t index) {
    return MoveInSave(path, [&](const PlayerSave& save) { return TakeOut(rules, save, index); });
}

Base::Result<StashMove, SaveFailure> TakeOutToSave(const std::string& path, const PW::GameRules& rules, const std::size_t index,
                                                   const std::span<const std::size_t> holder, const std::string_view slot) {
    return MoveInSave(path, [&](const PlayerSave& save) { return TakeOutTo(rules, save, index, holder, slot); });
}

} // namespace object_fps_pvp::client
