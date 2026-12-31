#pragma once

// The quests' page as data (quest-board declaration 4.7): what it shows of the quests, the save and the player's inventory, as
// pure functions (client/QuestScreen puts them on the page). Its canvas: assets/object_fps_pvp/ui/pvp_quests.json; where the
// player's slots stand in it: ui/quests.json.
//
// On the left what the player carries, what a delivery would take of it marked; on the right the quests, of a tab, and the
// one selected: what it asks for, how much of that is there and where, what it gives, and one sentence over its button.

#include "object_fps_pvp/client/InventoryView.hpp"
#include "object_fps_pvp/client/Quests.hpp"
#include "object_fps_pvp/present/InventoryTooltip.hpp"
#include "object_fps_pvp/present/UiLines.hpp"

#include "engine/ui/UiRoot.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

// The quests of a page of the list, the objectives of a page of a quest's, and the lines its reward has.
inline constexpr std::size_t kQuestRows = 7;
inline constexpr std::size_t kQuestGoalRows = 3;
inline constexpr std::size_t kQuestRewardRows = 3;

// What the last press on the page came to, of its quest: said while that one is selected. good: what was asked for was done.
struct QuestResult final {
    std::string quest;
    std::string text;
    bool good = false;
    bool accepted = false;
};

// What the player chose of the page. done: the tab of the quests done (else of those to do). selected: a quest's id, so that a
// list that changes keeps it (not in the tab: its first is). delivered: those delivered since the tab came, still where they were.
struct QuestPageState final {
    bool done = false;
    std::string selected{};
    std::vector<std::string> delivered{};
    std::uint32_t goalPage = 0;
    std::uint32_t packPage = 0;
    std::optional<QuestResult> result{};
};

// A delivery on its way: its quest, how many of each it asks for there were, and what of the player's it takes.
struct QuestOnItsWay final {
    std::string quest;
    std::vector<QuestCount> have;
    std::vector<world::ItemPart> parts;
};

// What there is to show. unread: why the save cannot be read or used (empty: it can). held: why nothing can be delivered here or
// now, whatever is there (empty: it can). busy: something asked waits, so nothing can be delivered until it is over. inventory: the
// player's alone, nothing searched, no window.
struct QuestMoment final {
    const QuestContent& quests;
    const PlayerSave& save;
    const world::ItemTables& tables;
    const InventorySnapshot& inventory;
    std::uint32_t handSlot = 0;
    std::string unread{};
    std::string held{};
    bool busy = false;
    std::optional<QuestOnItsWay> onItsWay{};
};

// What the button does now.
enum class QuestButton : std::uint8_t { Nothing, Accept, Deliver };

// The page. list: the quests of the tab, by id; first: the place there of the page's first row; selected: of the selected one
// (none: the tab is empty). button: what a press does.
struct QuestPage final {
    std::vector<std::string> list;
    std::size_t first = 0;
    std::optional<std::size_t> selected;
    QuestButton button = QuestButton::Nothing;
    std::uint32_t goalPages = 1;
    std::uint32_t packPages = 1;
    GYO::Engine::Ui::UiBindings bindings;
};
[[nodiscard]] QuestPage QuestPageOf(const QuestMoment& moment, const present::UiLines& lines, const present::QuestPageSettings& settings,
                                    const QuestPageState& state);

} // namespace object_fps_pvp::client
