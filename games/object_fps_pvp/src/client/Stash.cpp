#include "object_fps_pvp/client/Stash.hpp"

#include "object_fps_pvp/client/CarriedPlacer.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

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
    }
    return "Unknown";
}

namespace {

StashMove Refused(const PlayerSave& save, const StashRefusalCode code, std::string detail = {}) {
    StashMove move;
    move.refused = StashRefusal{code, std::move(detail)};
    move.save = save;
    return move;
}

// The move done to the save at path: written once when it was not refused.
template <class Move>
Base::Result<StashMove, SaveFailure> MoveInSave(const std::string& path, const Move& move) {
    auto save = ReadSave(path);
    if (!save) return Base::Err(std::move(save).error());
    StashMove moved = move(*save);
    if (moved.refused) return moved;
    auto written = WriteSave(path, moved.save);
    if (!written) return Base::Err(std::move(written).error());
    return moved;
}

} // namespace

StashMove PutAway(const PlayerSave& save, const std::size_t index) {
    if (index >= save.carried.size()) return Refused(save, StashRefusalCode::NoEntry);
    StashMove move;
    move.save = save;
    StashOf(move.save, save.carried[index]);
    move.save.carried.erase(move.save.carried.begin() + static_cast<std::ptrdiff_t>(index));
    return move;
}

StashMove TakeOut(const PW::GameRules& rules, const PlayerSave& save, const std::size_t index) {
    if (index >= save.stash.size()) return Refused(save, StashRefusalCode::NoEntry);
    const StashedItem& stashed = save.stash[index];
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, stashed.item);
    if (!definition) return Refused(save, StashRefusalCode::UnknownItem, stashed.item);
    std::string reason;
    if (!PW::PlanInstance(rules, *definition, stashed.rounds, stashed.count, reason)) return Refused(save, StashRefusalCode::BadState, reason);
    CarriedPlacer placer(rules, save.carried);
    PlacedItem placed = placer.Place(PW::PickupContent{*definition, stashed.rounds, stashed.count});
    if (placed.refused) {
        return Refused(save, *placed.refused == PW::PickupRefusal::NoSlot ? StashRefusalCode::NoSlot : StashRefusalCode::NoRoom);
    }
    StashMove move;
    move.save = save;
    move.save.carried = placer.Carried();
    if (placed.left == 0) {
        move.save.stash.erase(move.save.stash.begin() + static_cast<std::ptrdiff_t>(index));
    } else {
        move.save.stash[index].count = placed.left;
    }
    move.slots = std::move(placed.slots);
    move.left = placed.left;
    return move;
}

Base::Result<StashMove, SaveFailure> PutAwayInSave(const std::string& path, const std::size_t index) {
    return MoveInSave(path, [&](const PlayerSave& save) { return PutAway(save, index); });
}

Base::Result<StashMove, SaveFailure> TakeOutOfSave(const std::string& path, const PW::GameRules& rules, const std::size_t index) {
    return MoveInSave(path, [&](const PlayerSave& save) { return TakeOut(rules, save, index); });
}

} // namespace object_fps_pvp::client
