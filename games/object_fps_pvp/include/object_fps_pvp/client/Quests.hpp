#pragma once

// The quests (quest-core declaration 2): what each one asks for and gives, read by the Client only, and what accepting
// and delivering one does to the player's save. The Match knows of none: a quest is about what the player brought back.
//
//   quests/quests.json              { "version": 1, "quests": ["lost_papers/quest.json"] }
//   quests/lost_papers/quest.json   { "version": 1, "id": "lost_papers",
//                                     "name": { "line": "quest.lost_papers.name", "text": "..." },
//                                     "text": { "line": "quest.lost_papers.text", "text": "..." },
//                                     "after": ["another_quest"],
//                                     "objectives": [ { "id": "papers", "deliver": { "item": "case_file", "count": 3 } } ],
//                                     "reward": { "items": [ { "item": "nail_ammo", "count": 60 } ] } }
//
// after: the quests that must be done before this one can be accepted (written always, empty for none). A reward's item
// is written as a pickup point's content (world/ItemContentFields.hpp): one instance each, its state checked by PlanInstance.
//
// The save keeps only which quests were accepted and which are done (SaveQuest). How much of an objective is there is
// counted from the carried list and the stash each time it is asked, never kept.

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

#include "engine/base/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// What a quest asks for: count of the item (its id in the item table), handed over at once with the others.
struct QuestObjective final {
    std::string id;
    std::string item;
    std::uint32_t count = 0;
    friend bool operator==(const QuestObjective&, const QuestObjective&) = default;
};

struct Quest final {
    std::string id;
    sim::ItemLine name;
    sim::ItemLine text;
    std::vector<std::string> after;
    std::vector<QuestObjective> objectives;
    std::vector<StashedItem> reward;
    friend bool operator==(const Quest&, const Quest&) = default;
};

// The installed quests, in the list's order.
struct QuestContent final {
    std::vector<Quest> quests;
    // The quest of this id (nullptr: none).
    [[nodiscard]] const Quest* Find(std::string_view id) const;
};

// A quest's file, its items checked against the item tables; nullopt with error naming what is wrong. Whether the quests
// of after exist is the whole set's question (LoadQuests).
[[nodiscard]] std::optional<Quest> ParseQuest(std::string_view text, const world::ItemTables& tables, std::string& error);

// The quests under the content root (quests/quests.json and the files it names, relative to it): nullopt with error
// naming the file and what is wrong, two quests with one id, a quest after one that is not there, or quests each after
// the other.
[[nodiscard]] std::optional<QuestContent> LoadQuests(const std::string& root, const world::ItemTables& tables, std::string& error);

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
