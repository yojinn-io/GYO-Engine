#pragma once

// The player's save (save-loadout declaration 6.1, 17.3): one file of the Client's in the player's directory
// (Screens.hpp SavePath), the single player's and the multiplayer's alike. What the player carries into a game, what it
// keeps outside (the stash), its record, and the game it entered that may still hold its items (the entry).
//
//   {
//     "version": 5,
//     "carried": [ { "item": "nailer_v2", "slot": "primary", "rounds": 12 }, { "item": "nail_ammo", "slot": "pocket_1", "count": 120 },
//                  { "item": "pack_basic", "slot": "backpack", "contents": [ { "item": "nail_ammo", "slot": "pack_1", "count": 60 } ] } ],
//     "stash":   [ { "item": "nail_ammo", "count": 30 }, { "item": "pack_basic", "contents": [ ... ] } ],
//     "record":  { "games": 3, "deaths": 5 },
//     "entry":   { "request": "<hex>", "match": "<hex>", "user": "<hex>", "where": { "room": 7, "gateway": "<address>" },
//                  "hold_seconds": 3, "received": true, "leg": { "world": 2, "counted": true } },
//     "quests":  [ { "id": "lost_papers", "done": false } ],
//     "merchants": { "games": 3, "taken": [ { "merchant": "outfitter", "offer": "nailer_kit", "count": 1 } ] }
//   }
//
// carried: entries of the entry's kind (world::CarriedItem; their order means nothing, the slot places each), a tree:
// contents, the items inside a container, each with its slot in the container (inventory-i4-data declaration 4.9), at
// most world::kMaxCarriedDepth deep. stash: an item's id and its state, no slot, and its contents as carried's. rounds,
// count and contents are written only when not 0 or empty (absent: 0, empty). record: required. Version 1 is version 2
// without contents (read as it is; a version 1 save with contents is not one).
// entry: optional; where is a Gateway's room ({room, gateway}) or a Match's address ({address}); hold_seconds is written
// when the seat rules had it (absent: the seat is kept until the game ends); leg, the last leg of the match the player
// was received on (EntryLeg), is written, and the version then 4, once there is one. Whether an item's id
// or a slot is known is not the save's question: the entry's plan asks it (world::PlanCarried), and the save keeps what
// it was given.
// quests: the quests accepted, in that order, and whether each is done; written, and the version then at least 3, only when there
// are any (an earlier version with quests is not one). An id the game has no quest of is kept as it is.
// merchants: how often the player took each offer that may be taken only so often, on the trip its games say
// (client/Merchants.hpp TripOf); written, and the version then 5, only when there are any. An offer the game does not have is
// kept until another trip's are written.

#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"

#include "engine/base/Result.hpp"
#include "engine/save_version/SaveVersion.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace object_fps_pvp::client {

// The newest version (5) and the oldest read (1). A save is written as the oldest version that has what is in it: 5 with
// offers taken, else 4 with an entry's leg, else 3 with quests, else 2. Every build of the game on a computer shares the player's directory, and an
// earlier one goes on reading a save without what it does not know.
inline constexpr GYO::Engine::SaveVersion::Policy kSaveVersion{5, 1};

// Why the save could not be read or written, or was read and is not to be used for what was asked.
enum class SaveFailureCode : std::uint8_t {
    NoDirectory = 1,  // the player has no directory (ClientStart::dataDirectory)
    ReadFailed,       // the file is there and could not be read (the IO error's text in the detail)
    BadSave,          // the file is not a save of this version (what was wrong in the detail)
    WriteFailed,      // the file could not be written, or the save is not one a file can hold; the file is as it was
};
[[nodiscard]] const char* ToString(SaveFailureCode code) noexcept;
using SaveFailure = GYO::Engine::Base::Error<SaveFailureCode>;

// An item in the stash: its definition's id, its state (a weapon's rounds, a stack's count; 0 for none) and, for a
// container, the items inside it (each in its slot of the container).
struct StashedItem final {
    std::string item;
    std::uint32_t rounds = 0;
    std::uint32_t count = 0;
    std::vector<world::CarriedItem> contents{};
    friend bool operator==(const StashedItem&, const StashedItem&) = default;
};

// The games the player entered and the deaths it had in them.
struct PlayerRecord final {
    std::uint64_t games = 0;
    std::uint64_t deaths = 0;
    friend bool operator==(const PlayerRecord&, const PlayerRecord&) = default;
};
// What a single player's game adds to the record: itself and the deaths in it, or nothing when it is not in the record
// (world::CountsInRecord). The functions below add what they are given; whether a game counts is not the save's to know.
[[nodiscard]] constexpr PlayerRecord GameInRecord(const bool counted, const std::uint64_t deaths) noexcept {
    return counted ? PlayerRecord{1, deaths} : PlayerRecord{};
}

// Where an entry's game is: a room of a Gateway (its address), or a Match reached by its address.
struct EntryRoom final {
    std::uint64_t room = 0;
    std::string gateway;
    friend bool operator==(const EntryRoom&, const EntryRoom&) = default;
};
struct EntryAddress final {
    std::string address;
    friend bool operator==(const EntryAddress&, const EntryAddress&) = default;
};

// A leg of a multiplayer game (pvp-save-next-leg declaration 5.2): which World of the Match (its generation: another for
// each leg, also when the same map comes round again), and whether it is in the player's record (world::CountsInRecord).
struct EntryLeg final {
    std::uint32_t world = 0;
    bool counted = true;
    friend bool operator==(const EntryLeg&, const EntryLeg&) = default;
};

// A multiplayer game the player entered (save-loadout declaration 17.3): the entry's request, the Match and the user it
// entered as, where that game is, how long the Match keeps a seat (its seat rules', when it entered; nullopt: until the
// game ends), whether the Match's receipt was written, and the last leg one was written on (nullopt: none yet, or a save
// from before legs were noted, whose game counts).
struct SaveEntry final {
    std::uint64_t request = 0;
    std::uint64_t match = 0;
    std::uint64_t user = 0;
    std::variant<EntryRoom, EntryAddress> where;
    std::optional<double> holdSeconds;
    bool received = false;
    std::optional<EntryLeg> leg{};
    friend bool operator==(const SaveEntry&, const SaveEntry&) = default;
};

// A quest the player accepted (its id in the quests' data; client/Quests.hpp), and whether it is delivered.
struct SaveQuest final {
    std::string id;
    bool done = false;
    friend bool operator==(const SaveQuest&, const SaveQuest&) = default;
};

// The offers of the merchants that may be taken only so often, as the player took them on one trip (games: the trip's
// number), each once and at least 1 time. None taken: no trip's (games 0).
struct TakenOffer final {
    std::string merchant;
    std::string offer;
    std::uint32_t count = 0;
    friend bool operator==(const TakenOffer&, const TakenOffer&) = default;
};
struct SaveMerchants final {
    std::uint64_t games = 0;
    std::vector<TakenOffer> taken;
    friend bool operator==(const SaveMerchants&, const SaveMerchants&) = default;
};

// What the player carries, and whose it is (the file's carried and entry). With no match it is at home, the save's to change.
// With one whose receipt is not here yet (Unsettled), the whole of it is given to that multiplayer game; once received, it
// is only what the player took up since.
struct SavedBody final {
    std::vector<world::CarriedItem> items;
    std::optional<SaveEntry> match;
    friend bool operator==(const SavedBody&, const SavedBody&) = default;
};

struct PlayerSave final {
    SavedBody body;
    std::vector<StashedItem> stash;
    PlayerRecord record;
    std::vector<SaveQuest> quests;
    SaveMerchants merchants;
    friend bool operator==(const PlayerSave&, const PlayerSave&) = default;
};

// The save at path; the empty save when the file is not there (a new player).
[[nodiscard]] GYO::Engine::Base::Result<PlayerSave, SaveFailure> ReadSave(const std::string& path);
// Writes the whole save as the file at path (in one step: WriteLocalText).
[[nodiscard]] GYO::Engine::Base::Result<void, SaveFailure> WriteSave(const std::string& path, const PlayerSave& save);
// The save at path read, changed and written whole, so what change does not touch stays as it is: every write of the
// save goes this way. A change that says nothing changed (false) is not written. A save that does not read is not
// written. The save after it (not written: as it was read).
[[nodiscard]] GYO::Engine::Base::Result<PlayerSave, SaveFailure> RewriteSaveIf(const std::string& path,
                                                                               const std::function<bool(PlayerSave&)>& change);
// RewriteSave with a change that always writes.
[[nodiscard]] GYO::Engine::Base::Result<PlayerSave, SaveFailure> RewriteSave(const std::string& path,
                                                                             const std::function<void(PlayerSave&)>& change);

// Whether the carried list was handed in to a Match whose receipt is not in the save yet: the Match has the items and the
// save still has them too. Until the game is joined again and settled, or given up, nothing may change that list or use
// it: the receipt will empty it, and the settlement gives back what was handed in, whatever became of it here.
[[nodiscard]] bool Unsettled(const PlayerSave& save) noexcept;

// The entries of the list a player entered with that the entry refused (CarriedRefusal::index, a place in entered in
// pre-order; one outside entered is no entry), moved from the carried list to the stash's top with their state and what
// is inside them: the carried list becomes entered without them (a container whose entry was refused goes whole; one
// whose content was refused stays, without it). None refused: the save is as it was. The refusals are the player's own (the World keeps every user's:
// the caller gives this user's).
void StashRefused(PlayerSave& save, const world::ItemTables& tables, std::span<const world::CarriedItem> entered, std::span<const world::CarriedRefusal> refused);

// A carried item put in the stash, its state and what is inside it with it: the one way in (pvp-currency declaration 3.3).
// What stacks fills the stacks of it that are there first, in the stash's order, and what is left goes to the end; no
// other item changes its place, and what is there already is not put together. Joins none and is joined by none: an item
// that does not stack, one the game does not know, a state it does not make (PlanInstance), one with something inside.
// The carried list is the caller's to change. tables: the items the game reads, the same of all that take them here.
void AddToStash(PlayerSave& save, const world::ItemTables& tables, const world::CarriedItem& item);

// A single player's game settled (save-loadout declaration 6.2, 6.7): the game added to the record, and the carried
// list is what the player has now. Only a game that took the carried items is settled (sim::EntryRules).
void SettleSoloGame(PlayerSave& save, std::span<const world::CarriedItem> now, const PlayerRecord& game);

// A single player's round that failed, or was given up (pvp-extraction-loop declaration 2.3): the game added to the
// record; the carried list stays what the player entered with. Not so at a Match: there the items were handed in, and a
// failed round is settled with none (SettleMultiGame).
void FailSoloGame(PlayerSave& save, const PlayerRecord& game);

// The Match's first receipt of a multiplayer entry (save-loadout declaration 6.3 point 4, 6.7): the carried list is
// in the Match now (empty here), the entries of entered it refused (RefusedEntry::index, in pre-order as StashRefused;
// one outside entered is no entry) go to the stash with their state and what is inside them, and, when the save's entry is
// this request's, the receipt is written and the leg reached (ReachLeg).
void TakeReceipt(PlayerSave& save, const world::ItemTables& tables, std::uint64_t request, std::span<const world::CarriedItem> entered,
                 std::span<const world::RefusedEntry> refused, const EntryLeg& leg);

// The entry of this request is on leg: another than the one it names is a game more, if that leg is in the record (its
// deaths come with the settlement). The one it names already, or an entry of another request: the save is as it was.
void ReachLeg(PlayerSave& save, std::uint64_t request, const EntryLeg& leg);

// A multiplayer game the Match settled (CarriedOut; save-loadout declaration 6.5, 6.7, 17.3), in one write: when the
// receipt was not taken (it was lost) its step first (the refused entries to the stash) and the carried
// list -- the entered list then -- is replaced below, not stashed; when it was, a carried list that is not empty (two
// Clients on one directory) goes to the stash, not lost. The leg it was settled on is reached (ReachLeg: its receipt may
// not have come). Then the carried list is what the player carried out; deaths, those in the record, are added; the entry
// is cleared.
void SettleMultiGame(PlayerSave& save, const world::ItemTables& tables, bool receiptTaken, std::span<const world::CarriedItem> entered,
                     const world::CarriedOut& out, std::uint64_t deaths);

// A multiplayer game given up for good (the menu's leave, or ResumeMatch judging the game ended or the player cancelling
// it; disconnect-keep-seat declaration 4.7, 4.11), in one write. When the save's entry is this request's it is cleared,
// and the record changes only when its receipt was written (the carried list went to the Match): deaths, those in the
// record, are added, and one more for leaving it when the leg it names is in the record. Not received: the record does
// not change. An entry of another request stays as it is, and the deaths are added.
void AbandonEntry(PlayerSave& save, std::uint64_t request, std::uint64_t deaths);

// A new game that uses what the player carries begins: the match the save still names is given up (AbandonEntry, with no
// deaths of that game: it wrote them as it was left, and those it could not write are not known here). None named: the
// save is as it was.
void AbandonLastMatch(PlayerSave& save);
// The same for the save at path, written only when it named one; the save after it.
[[nodiscard]] GYO::Engine::Base::Result<PlayerSave, SaveFailure> AbandonLastMatchInSave(const std::string& path);

// The player's words for a failure.
[[nodiscard]] std::string SaveText(const present::UiLines& lines, const SaveFailure& failure);

// A write of the save that failed, in the game's log: what was being written and why it failed.
void LogSaveFailure(std::string_view what, const SaveFailure& failure);

} // namespace object_fps_pvp::client
