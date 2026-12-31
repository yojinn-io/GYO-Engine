#include "client/QuestText.hpp"

#include "object_fps_pvp/world/Carried.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace object_fps_pvp::client {

namespace Ui = GYO::Engine::Ui;

using present::Tell;
using present::UiLine;

namespace {

std::string RewardText(const present::UiLines& lines, const world::ItemTables& tables, const world::QuestReward& given) {
    std::string name = NameOfItem(tables, given.item);
    if (given.rounds != 0) return Tell(lines, UiLine::QuestRounds, {{"item", std::move(name)}, {"rounds", std::to_string(given.rounds)}});
    if (given.count != 0) return Tell(lines, UiLine::QuestTimes, {{"item", std::move(name)}, {"count", std::to_string(given.count)}});
    return name;
}

} // namespace

std::string ToneName(const Tone tone) {
    switch (tone) {
    case Tone::Plain: return "plain";
    case Tone::Quiet: return "quiet";
    case Tone::Good: return "good";
    case Tone::Bad: return "bad";
    }
    return "plain";
}

void SetSaid(Ui::UiBindings& bindings, const Sentence& sentence) {
    bindings.Set("said", sentence.text);
    bindings.Set("said_tone", ToneName(sentence.tone));
}

std::string NameOfItem(const world::ItemTables& tables, const std::string_view item) {
    const std::optional<std::uint32_t> at = world::FindItem(tables, item);
    return at ? tables.items[*at].name.text : std::string(item);
}

std::string ShortText(const present::UiLines& lines, const world::ItemTables& tables, const world::Quest& quest,
                      const std::span<const std::uint32_t> missing) {
    std::uint64_t all = 0;
    std::size_t kinds = 0;
    std::size_t last = 0;
    for (std::size_t i = 0; i < missing.size(); ++i) {
        if (missing[i] == 0) continue;
        all += missing[i];
        ++kinds;
        last = i;
    }
    if (kinds == 0) return {};
    if (kinds > 1) return Tell(lines, UiLine::QuestShortMany, {{"count", std::to_string(all)}});
    return Tell(lines, UiLine::QuestShort, {{"counted", present::ItemCounted(lines, tables.items, quest.objectives[last].item, all)}});
}

std::vector<std::string> RewardTexts(const present::UiLines& lines, const world::ItemTables& tables, const world::Quest& quest) {
    const std::size_t told = quest.reward.size() > kQuestRewardRows ? kQuestRewardRows - 1 : quest.reward.size();
    std::vector<std::string> texts;
    for (std::size_t i = 0; i < told; ++i) texts.push_back(RewardText(lines, tables, quest.reward[i]));
    if (told < quest.reward.size()) texts.push_back(Tell(lines, UiLine::QuestMore, {{"count", std::to_string(quest.reward.size() - told)}}));
    return texts;
}

void SetPages(Ui::UiBindings& bindings, const std::string& name, const std::size_t page, const std::size_t pages) {
    bindings.Set(name + "_paged", pages > 1);
    bindings.Set(name + "_page", std::to_string(page + 1) + " / " + std::to_string(pages));
}

void SetOwnSlots(Ui::UiBindings& bindings, const InventoryCells& cells, const bool wears) {
    constexpr std::array<std::pair<InventoryList, const char*>, 4> kLists{
        {{InventoryList::Weapon, "weapons"}, {InventoryList::Gear, "gear"}, {InventoryList::Pocket, "pockets"}, {InventoryList::Pack, "pack"}}};
    for (const auto& [list, name] : kLists) bindings.Set(name, cells.Of(list).list);
    SetPages(bindings, "pack", cells.Of(InventoryList::Pack).page, cells.Of(InventoryList::Pack).pages);
    bindings.Set("pack_none", !wears);
}

} // namespace object_fps_pvp::client
