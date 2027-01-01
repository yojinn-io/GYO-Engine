#pragma once

// The player's stash during a game. What is carried is the World's, and what goes between the two goes as a request
// (StashRequests); where the game does not take the save's items (sim::CarriedEntry::Taken) nothing does, and the stash is
// only shown. Whoever keeps the stash writes first what makes fewer items and then what makes more: a game
// that stops anywhere between has lost one at worst, never doubled one.
//
//   Single player  the stash is in memory from when the player is made to the game's end: the file is written whole,
//                  both the stash and what is carried, or not at all (a game given up leaves the file as it was)
//   Multiplayer    each change is the file's at once: what is carried is the Match's to settle

#include "client/ClientExchange.hpp"
#include "client/StashRequests.hpp"
#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/Quests.hpp"

#include "engine/base/Result.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace object_fps_pvp::client {

struct GameOrigin;

// Frame World. save: as it is now (inMemory: the one that counts, of which only what PutOwnInto puts is used; else
// the file as last read). read: it was. writeAsked: a page was closed that the file is written at (inMemory). answers: what
// came this frame of what was asked, its items in the stash already, or delivered. quests: the installed ones (none: nothing
// is delivered). waitingSince: when a change of the screen began to wait for the rest.
struct OwnStash final {
    static constexpr bool kInSummary = false;
    StashRequests* requests = nullptr;
    std::string path;
    bool inMemory = false;
    PlayerSave save{};
    bool read = false;
    bool writeAsked = false;
    std::vector<StashAnswer> answers{};
    std::shared_ptr<const world::QuestContent> quests{};
    std::optional<GYO::Engine::WorldTime::Nanoseconds> waitingSince{};
};

// The save changed (change says whether it did: RewriteSaveIf); own.save is then as the change left it. Fails as the file does.
[[nodiscard]] GYO::Engine::Base::Result<void, SaveFailure> ChangeOwn(OwnStash& own, const std::function<bool(PlayerSave&)>& change);
// The file read again (in memory: nothing to read).
[[nodiscard]] GYO::Engine::Base::Result<void, SaveFailure> ReadOwn(OwnStash& own);

// The player's own part of the save as a single player's game has it in memory, into the save about to be written with what
// is carried (WriteOwnSave, EndSoloGame): what else the game changes only in memory goes in here.
void PutOwnInto(const OwnStash& own, PlayerSave& save);

// A page is closed that the file is written at: once nothing asked waits, the stash and what the player carries go into it
// together (WriteOwnSave; the record is the settlement's). Not of a player that is dead, a round that is over or a game about
// to be left: the file stays as it was. In a multiplayer game, and where the stage takes nothing, nothing is written.
void AskOwnSave(OwnStash& own);

// A row of the stash as a page shows it: its item, and where it is in the stash (none: it is on its way out).
struct StashRow final {
    StashedItem item;
    std::optional<std::size_t> place;
};
[[nodiscard]] std::vector<StashRow> RowsOf(const OwnStash& own);

// The delivery asked and not over (none: none is). The pieces of the stash it is given are named by where they are, so until
// then nothing is taken out of the stash; what comes joins its stacks, the rest at its end: none moves, none gets smaller.
[[nodiscard]] std::optional<AskedDelivery> WaitingDelivery(const OwnStash& own);

// The item at place taken out of the stash and asked into the World: into the slot of the holder (slot 0: into the
// container). shown: its id in the item table, as the page has it. The player's words for why nothing was taken or asked:
// another item is there by now, what is carried is not settled (Unsettled), a delivery waits, the save does not read or write
// (empty: asked).
[[nodiscard]] std::string AskTakeOut(OwnStash& own, const ClientView& view, const present::UiLines& lines, std::size_t place, std::string_view shown,
                                     GYO::Kernel::EntityId holder, std::uint32_t slot);
// The player's item in the World, whole, asked into the stash; as AskTakeOut's words.
[[nodiscard]] std::string AskPutAway(OwnStash& own, const ClientView& view, const present::UiLines& lines, GYO::Kernel::EntityId item);
// The same of several, or parts of stacks, all or none; delivery: what they are delivered for (StashAsked::delivery).
[[nodiscard]] std::string AskPutAway(OwnStash& own, const ClientView& view, const present::UiLines& lines, std::vector<world::ItemPart> parts,
                                     std::optional<AskedDelivery> delivery);
// A merchant's trade asked of the World, all of it or none: the parts of what the player carries are the merchant's, and the
// items the player's (none of either is ever in the stash). The request's number.
std::uint64_t AskGive(OwnStash& own, const ClientView& view, std::vector<world::CarriedItem> items, std::vector<world::ItemPart> parts = {});
// The same of an offer that may be taken only so often: counted in the save first. As AskTakeOut's words when it was not
// asked: how many games the save has is not settled, or the save does not read or write.
[[nodiscard]] std::variant<std::uint64_t, std::string> AskLimited(OwnStash& own, const ClientView& view, const present::UiLines& lines,
                                                                  std::vector<world::CarriedItem> items, std::vector<world::ItemPart> parts,
                                                                  const world::Merchant& merchant, const world::MerchantOffer& offer);

// WriteOwnSave as an order target: before what ends a single player's game.
struct WriteOwnSaveSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.WriteOwnSave";
};
// The game screen: the resource and its Systems (WriteOwnSave; WaitForStash holds a change of the screen that leaves the
// connection until what was asked is answered, for reconnect.leave_wait_seconds at most, those of a leave by the menu among
// them).
void BuildOwnStash(GYO::Engine::Orchestration::WorldSetup& setup, StashRequests& requests, std::string path, bool inMemory,
                   std::shared_ptr<const world::QuestContent> quests);
// The Frame World's in, before the picture is taken: the answer to a request was put after the picture that has it carried
// out, so a picture taken with no request waiting is one with all of them in it. The items of a delivery go to its quest in
// the same change of the save (StashAnswer::end).
void TakeStashAnswers(GYO::Kernel::World& world);

// The Worlds of a multiplayer game are gone: what the Match answered, and what was never sent, goes into the save the game
// was played from (origin's).
// The items of a delivery are put away and no more: the quest is as it was, and can be delivered from the stash.
void SettleStash(StashRequests& requests, const GameOrigin& origin);

} // namespace object_fps_pvp::client
