#pragma once

// What accepting and delivering a quest (quest-core declaration 2, quest-board declaration 4.5; what each asks for and gives
// is world/Quests.hpp's) does to the player's save, and which of the player's items a delivery takes.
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
#include <vector>

namespace object_fps_pvp::client {

using world::Quest;
using world::QuestContent;
using world::QuestObjective;

// An item the player carries that counts for an objective, by its id in the item table: how many it is (a stack's count,
// any other item 1).
struct CarriedPieces final {
    GYO::Kernel::EntityId id = 0;
    std::string item;
    std::uint32_t pieces = 0;
    bool stacks = false;
    bool inHand = false;
    friend bool operator==(const CarriedPieces&, const CarriedPieces&) = default;
};
// Those of the picture, in the places' order: the player's own slots, the worn containers', then what is shut away in one
// not worn. Not a container with something in it, nor an item whose state is not one of its own (PlanInstance). handSlot:
// the player's slot in hand (0: none).
[[nodiscard]] std::vector<CarriedPieces> CarriedPiecesOf(const InventorySnapshot& inventory, const world::ItemTables& tables, std::uint32_t handSlot);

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
    // Ready: what a delivery takes, by the objectives' order. What is carried first, then the stash's, each in the order all
    // takings have (TakeOrder.hpp). A part of a stack says how many (never the stack whole: it may have grown by then).
    std::vector<world::ItemPart> takesCarried{};
    std::vector<StashedItem> takesStashed{};
};
// save: its quests and its stash (what it carries is not asked). The stash's items count as the carried do, inside a
// container too.
[[nodiscard]] QuestStatus StatusOf(const Quest& quest, const PlayerSave& save, std::span<const CarriedPieces> carried, const world::ItemTables& tables);

// Why a quest was not accepted, or not delivered.
enum class QuestRefusal : std::uint8_t {
    Locked = 1,   // a quest of its after is not done
    Accepted,     // accepted already
    NotAccepted,  // nothing to deliver for
    Done,
    Short,  // an objective has less than it asks for
};

// The quest accepted in the save; refused (the save as it was).
[[nodiscard]] std::optional<QuestRefusal> AcceptQuest(PlayerSave& save, const Quest& quest);
// The quest delivered with what of the carried items was brought (StatusOf's takesCarried, out of the World by now): what
// more it asks for leaves the stash, the reward goes there and the quest is done; what was brought beyond what it asks for
// goes there too. Refused: the save as it was, what was brought in none of it.
[[nodiscard]] std::optional<QuestRefusal> DeliverQuest(PlayerSave& save, const world::ItemTables& tables, const Quest& quest,
                                                       const std::vector<world::CarriedItem>& brought);

} // namespace object_fps_pvp::client
