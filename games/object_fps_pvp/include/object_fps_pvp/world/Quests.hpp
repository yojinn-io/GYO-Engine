#pragma once

// The quests (quest-core declaration 2, quest-board declaration 3): what each one asks for and gives. The game's Client
// alone loads them; what accepting and delivering one does is client/Quests.hpp's. The Match knows of none: a quest is
// about what the player brought back.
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

#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Merchants.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

struct GameContent;

// What a quest asks for: count of the item (its id in the item table), handed over at once with the others.
struct QuestObjective final {
    std::string id;
    std::string item;
    std::uint32_t count = 0;
    friend bool operator==(const QuestObjective&, const QuestObjective&) = default;
};

// An item a quest gives: its id in the item table (not its place there: what is kept of it is a save's) and its state (a
// weapon's rounds, a stack's count; 0 for none).
struct QuestReward final {
    std::string item;
    std::uint32_t rounds = 0;
    std::uint32_t count = 0;
    friend bool operator==(const QuestReward&, const QuestReward&) = default;
};

struct Quest final {
    std::string id;
    sim::ItemLine name;
    sim::ItemLine text;
    std::vector<std::string> after;
    std::vector<QuestObjective> objectives;
    std::vector<QuestReward> reward;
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
[[nodiscard]] std::optional<Quest> ParseQuest(std::string_view text, const ItemTables& tables, std::string& error);

// The quests under the content root (quests/quests.json and the files it names, relative to it): nullopt with error
// naming the file and what is wrong; also two quests with one id, a quest after one that is not there, quests each after
// the other, and a line id whose text is another one in the game's content, in a merchant or in another quest.
[[nodiscard]] std::optional<QuestContent> LoadQuests(const std::string& root, const GameContent& game, const MerchantContent& merchants, std::string& error);

} // namespace object_fps_pvp::world
