#pragma once

// What accepting and delivering a quest (quest-core declaration 2; what each asks for and gives is world/Quests.hpp's) does
// to the player's save.
//
// The save keeps only which quests were accepted and which are done (SaveQuest). How much of an objective is there is
// counted from the carried list and the stash each time it is asked, never kept.

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Quests.hpp"

#include "engine/base/Result.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

using world::Quest;
using world::QuestContent;
using world::QuestObjective;

// Where a quest stands for a save.
enum class QuestState : std::uint8_t {
    Locked = 1,  // a quest of its after is not done
    Open,        // can be accepted
    Accepted,    // accepted, not all it asks for is there
    Ready,       // all it asks for is there
    Done,
};
struct QuestStatus final {
    QuestState state = QuestState::Locked;
    // How many of each objective's item the save has, carried and stashed, by the objectives' order.
    std::vector<std::uint64_t> have;
};
// What counts: an item anywhere in the carried list or the stash, inside a container too; a stack by its count, any
// other item 1. Not a container with something in it, nor an item whose state is not one of its own (PlanInstance).
[[nodiscard]] QuestStatus StatusOf(const Quest& quest, const PlayerSave& save, const world::ItemTables& tables);

// Why a quest was not accepted, or not delivered.
enum class QuestRefusal : std::uint8_t {
    Locked = 1,   // a quest of its after is not done
    Accepted,     // accepted already
    NotAccepted,  // nothing to deliver for
    Done,
    Short,      // an objective has less than it asks for (StatusOf says which)
    Unsettled,  // the carried list is in a Match (client::Unsettled)
};

// The quest accepted in the save; refused (the save as it was).
[[nodiscard]] std::optional<QuestRefusal> AcceptQuest(PlayerSave& save, const Quest& quest);
// The quest delivered: what it asks for leaves the save, whole items and parts of a stack, the carried list's first, then
// the stash's, each list in its order and an item before what is inside it (a container emptied so stays: it had something
// in it); the reward goes to the stash's end and the quest is done. Refused: the save as it was, nothing of it taken.
[[nodiscard]] std::optional<QuestRefusal> DeliverQuest(PlayerSave& save, const world::ItemTables& tables, const Quest& quest);

// The same done to the save at path: read, judged as it is there, and written once when it was not refused. A save that
// does not read is not written (its failure); a write that fails, its failure.
[[nodiscard]] GYO::Engine::Base::Result<std::optional<QuestRefusal>, SaveFailure> AcceptQuestInSave(const std::string& path, const Quest& quest);
[[nodiscard]] GYO::Engine::Base::Result<std::optional<QuestRefusal>, SaveFailure> DeliverQuestInSave(const std::string& path, const world::ItemTables& tables,
                                                                                                     const Quest& quest);

} // namespace object_fps_pvp::client
