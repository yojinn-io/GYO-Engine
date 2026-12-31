#pragma once

// What accepting and delivering a quest (quest-core declaration 2, quest-board declaration 4.5; what each asks for and gives
// is world/Quests.hpp's) does to the player's save, and which of the player's items count for one. Which of them are given is the player's to say
// (Basket.hpp).
//
// The save keeps only which quests were accepted and which are done (SaveQuest). How much of an objective is there is
// counted each time it is asked, never kept. What the player carries is the World's, so it is taken there and brought back
// before the save is changed (DeliverQuest): a game that stops in between has lost those items, not doubled anything.

#include "object_fps_pvp/client/InventoryView.hpp"
#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Quests.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

using world::Quest;
using world::QuestContent;
using world::QuestObjective;

// Where an item is that counts for an objective.
enum class PieceFrom : std::uint8_t {
    Carried = 1,  // the World's
    Stash,
};
// Such an item, or as much of it as is given: how many it is (a stack's count, any other item 1).
struct QuestPiece final {
    PieceFrom from = PieceFrom::Carried;
    // Carried: its id. The stash's have none: which of them it is, each counted before what is inside it. That is another item
    // once the stash changes, so a piece kept is compared with those there now before it is used (FindPiece).
    std::uint64_t at = 0;
    std::string item;  // its id in the item table
    std::uint32_t rounds = 0;
    std::uint32_t pieces = 0;
    bool stacks = false;
    friend bool operator==(const QuestPiece&, const QuestPiece&) = default;
};
// Those the player carries, as the picture has them: the player's own slots, the worn containers', then what is shut away in
// one not worn. Here as in the stash not a container with something in it, nor an item whose state is not one of its own
// (PlanInstance).
[[nodiscard]] std::vector<QuestPiece> CarriedPiecesOf(const InventorySnapshot& inventory, const world::ItemTables& tables);
// The stash's, inside a container too.
[[nodiscard]] std::vector<QuestPiece> StashedPiecesOf(const std::vector<StashedItem>& stash, const world::ItemTables& tables);
// The piece as it is now, of those there (nullptr: it is not there any more). Of the stash one of the same item with the same
// rounds in its place is it: nothing tells the two apart. How many there are is not compared.
[[nodiscard]] const QuestPiece* FindPiece(std::span<const QuestPiece> there, const QuestPiece& piece);
[[nodiscard]] std::uint64_t PiecesOf(std::span<const QuestPiece> pieces, std::string_view item);

// Where a quest stands for a save.
enum class QuestState : std::uint8_t {
    Locked = 1,  // a quest of its after is not done
    Open,        // can be accepted
    Accepted,    // accepted, not all it asks for is there
    Ready,       // all it asks for is there
    Done,
};
// How many of an objective's item there are.
struct QuestCount final {
    std::uint64_t carried = 0;
    std::uint64_t stashed = 0;
    friend bool operator==(const QuestCount&, const QuestCount&) = default;
};
struct QuestStatus final {
    QuestState state = QuestState::Locked;
    std::vector<QuestCount> have{};  // by the objectives' order
};
// save: its quests and its stash (what it carries is not asked).
[[nodiscard]] QuestStatus StatusOf(const Quest& quest, const PlayerSave& save, std::span<const QuestPiece> carried, const world::ItemTables& tables);

// Why a quest was not accepted, or not delivered.
enum class QuestRefusal : std::uint8_t {
    Locked = 1,   // a quest of its after is not done
    Accepted,     // accepted already
    NotAccepted,  // nothing to deliver for
    Done,
    Unfit,  // what is given is not just what it asks for (JustFills), or not there as it was
};
// Whether the pieces are what the quest asks for: all of it, no more of any and nothing else.
[[nodiscard]] bool JustFills(const Quest& quest, std::span<const QuestPiece> given);

// The quest accepted in the save; refused (the save as it was).
[[nodiscard]] std::optional<QuestRefusal> AcceptQuest(PlayerSave& save, const Quest& quest);
// The quest delivered with what was brought (out of the World by now) and those pieces of the stash: they leave it, the reward
// goes there and the quest is done. Refused: the save as it was, what was brought in none of it. No other item is taken for one
// that is missing: it would not be the one the player gave.
[[nodiscard]] std::optional<QuestRefusal> DeliverQuest(PlayerSave& save, const world::ItemTables& tables, const Quest& quest,
                                                       const std::vector<world::CarriedItem>& brought, std::span<const QuestPiece> stashed);

} // namespace object_fps_pvp::client
