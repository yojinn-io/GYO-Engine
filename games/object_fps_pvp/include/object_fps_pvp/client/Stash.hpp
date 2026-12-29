#pragma once

// The stash page's moves (safehouse phase 1 declaration section 4): an item between the save's carried list and its
// stash, or from one carried slot to another, the player's own doing. Put away, a carried item goes whole, its state and what is inside it with it, to the
// end of the stash (the stash has no slots and no stacks). Taken out, a stashed item goes into the carried list by the
// pickup's rule (CarriedPlacer), a container with what is inside it (not checked here: the entry checks it): what fits
// goes, the rest of a stack stays in the stash; or into a slot the player chose, whole (inventory-i4-ui declaration
// 4.7: the place checked as a move in the World is, world::CheckPlace). Nothing else of the save changes.

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/world/Carried.hpp"

#include "engine/base/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// Why nothing moved: no item at that place of its list; the rules know no such item; its state is not one of the
// item's, or it holds items but is no container (the reason in detail); no free slot of its kinds; no free slot and no
// stack of its kind with room. Into a chosen slot: no such slot (or no such holder); the slot's kind is none the item
// goes in; the item's tree would go too deep there; another item is in the slot. NotEmpty: a container the character
// can wear goes into the stash only with nothing in it. Unsettled: the carried list is in a Match (client::Unsettled).
enum class StashRefusalCode : std::uint8_t { NoEntry = 1, UnknownItem, BadState, NoSlot, NoRoom, NoSuchSlot, WrongKind, Cycle, TooDeep, SlotTaken, NotEmpty, Unsettled };
[[nodiscard]] const char* ToString(StashRefusalCode code) noexcept;
struct StashRefusal final {
    StashRefusalCode code = StashRefusalCode::NoEntry;
    std::string detail;
    friend bool operator==(const StashRefusal&, const StashRefusal&) = default;
};

// A move's result: the save after it (refused: as it was); the item it is about, as the save had it (moved: what moved,
// a taken-out stack the part that went; no item at that place: none); the slots a taken-out item went to and how much
// of its stack stayed in the stash.
struct StashMove final {
    std::optional<StashRefusal> refused;
    PlayerSave save;
    StashedItem item;
    std::vector<std::string> slots;
    std::uint32_t left = 0;
};

// The carried list's item at index put away into the stash.
[[nodiscard]] StashMove PutAway(const world::GameRules& rules, const PlayerSave& save, std::size_t index);
// The carried item at item (the indices that reach it in the carried list, a container's contents too) put away.
[[nodiscard]] StashMove PutAway(const world::GameRules& rules, const PlayerSave& save, std::span<const std::size_t> item);

// The carried item at item moved whole, what is inside it with it, into the slot named slot of the carried holder at
// holder (as TakeOutTo's; the indices as the list is before the move), as CarriedPlacer::Move moves it (left: what stays
// of a stack; no slot named: into the container at holder, where there is room).
[[nodiscard]] StashMove MoveCarried(const world::GameRules& rules, const PlayerSave& save, std::span<const std::size_t> item,
                                    std::span<const std::size_t> holder, std::optional<std::string_view> slot);

// The stash's item at index taken out into the carried list, by the rules' items and the character's slots.
[[nodiscard]] StashMove TakeOut(const world::GameRules& rules, const PlayerSave& save, std::size_t index);

// The stash's item at index taken out whole into the slot named slot of the carried holder at holder (the indices that
// reach it in the carried list; none: the character). Onto another item there: a stack
// of the same item takes what fits (left: what stays in the stash), else that item is put in its place in the stash. No
// slot named: what of it the container at holder has room for (CarriedPlacer::PlaceIn).
[[nodiscard]] StashMove TakeOutTo(const world::GameRules& rules, const PlayerSave& save, std::size_t index, std::span<const std::size_t> holder,
                                  std::optional<std::string_view> slot);

// The move done to the save at path: read, moved, and written once when something moved. Refused: not written. A save
// that does not read is not written (its failure); a write that fails, its failure. shown: the item (its id in the item
// table) the player was shown at that place; another there now (the file written since) is refused: NoEntry. A save whose
// carried list is not settled is not moved in at all: Unsettled.
[[nodiscard]] GYO::Engine::Base::Result<StashMove, SaveFailure> PutAwayInSave(const std::string& path, const world::GameRules& rules, std::size_t index);
[[nodiscard]] GYO::Engine::Base::Result<StashMove, SaveFailure> PutAwayInSave(const std::string& path, const world::GameRules& rules,
                                                                              std::span<const std::size_t> item, std::string_view shown);
[[nodiscard]] GYO::Engine::Base::Result<StashMove, SaveFailure> MoveCarriedInSave(const std::string& path, const world::GameRules& rules,
                                                                                  std::span<const std::size_t> item,
                                                                                  std::span<const std::size_t> holder, std::optional<std::string_view> slot,
                                                                                  std::string_view shown);
[[nodiscard]] GYO::Engine::Base::Result<StashMove, SaveFailure> TakeOutOfSave(const std::string& path, const world::GameRules& rules,
                                                                              std::size_t index);
[[nodiscard]] GYO::Engine::Base::Result<StashMove, SaveFailure> TakeOutToSave(const std::string& path, const world::GameRules& rules,
                                                                              std::size_t index, std::span<const std::size_t> holder,
                                                                              std::optional<std::string_view> slot, std::string_view shown);

} // namespace object_fps_pvp::client
