#include "object_fps_pvp/client/Stash.hpp"

#include "object_fps_pvp/client/CarriedPlacer.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

#include <functional>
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
    case PW::PlaceProblem::Cycle: return StashRefusalCode::NoSuchSlot;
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

StashMove PutAway(const PlayerSave& save, const std::size_t index) {
    if (index >= save.carried.size()) return Refused(save, StashRefusalCode::NoEntry);
    StashMove move;
    move.save = save;
    AddToStash(move.save, save.carried[index]);
    move.save.carried.erase(move.save.carried.begin() + static_cast<std::ptrdiff_t>(index));
    move.item = move.save.stash.back();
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

Base::Result<StashMove, SaveFailure> TakeOutOfSave(const std::string& path, const PW::GameRules& rules, const std::size_t index) {
    return MoveInSave(path, [&](const PlayerSave& save) { return TakeOut(rules, save, index); });
}

Base::Result<StashMove, SaveFailure> TakeOutToSave(const std::string& path, const PW::GameRules& rules, const std::size_t index,
                                                   const std::span<const std::size_t> holder, const std::string_view slot) {
    return MoveInSave(path, [&](const PlayerSave& save) { return TakeOutTo(rules, save, index, holder, slot); });
}

} // namespace object_fps_pvp::client
