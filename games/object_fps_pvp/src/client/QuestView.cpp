#include "object_fps_pvp/client/QuestView.hpp"

#include "client/ListRows.hpp"
#include "client/QuestText.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace object_fps_pvp::client {

namespace Ui = GYO::Engine::Ui;

using present::Tell;
using present::UiLine;

namespace {

struct Entry final {
    const Quest* quest = nullptr;
    QuestStatus status;
};

std::uint64_t Have(const QuestCount& count) { return count.carried + count.stashed; }
std::string Text(const std::uint64_t number) { return std::to_string(number); }

// Every quest where it stands; one on its way as it was asked.
std::vector<Entry> EntriesOf(const QuestMoment& moment) {
    const std::vector<QuestPiece> carried = CarriedPiecesOf(moment.inventory, moment.tables);
    std::vector<Entry> entries;
    for (const Quest& quest : moment.quests.quests) {
        QuestStatus status = StatusOf(quest, moment.save, carried, moment.tables);
        const bool goes = moment.onItsWay && moment.onItsWay->quest == quest.id && moment.onItsWay->have.size() == quest.objectives.size();
        if (goes) status = {.state = QuestState::Ready, .have = moment.onItsWay->have};
        entries.push_back({&quest, std::move(status)});
    }
    return entries;
}

// What a quest asks for, in a word: its first objective, and how many more.
std::string AsksText(const QuestMoment& moment, const present::UiLines& lines, const Quest& quest) {
    const QuestObjective& first = quest.objectives.front();
    std::string text = Tell(lines, UiLine::QuestTimes, {{"item", NameOfItem(moment.tables, first.item)}, {"count", Text(first.count)}});
    if (quest.objectives.size() == 1) return text;
    return Tell(lines, UiLine::QuestAndMore, {{"first", std::move(text)}, {"count", Text(quest.objectives.size() - 1)}});
}
// How far a quest accepted has come: its one objective's count, or how many of its objectives are met.
std::string ProgressText(const present::UiLines& lines, const Entry& entry) {
    const std::vector<QuestObjective>& goals = entry.quest->objectives;
    if (goals.size() == 1) return Tell(lines, UiLine::QuestHave, {{"have", Text(Have(entry.status.have.front()))}, {"count", Text(goals.front().count)}});
    std::size_t met = 0;
    for (std::size_t i = 0; i < goals.size(); ++i) met += Have(entry.status.have[i]) >= goals[i].count ? 1 : 0;
    return Tell(lines, UiLine::QuestParts, {{"all", Text(goals.size())}, {"met", Text(met)}});
}

UiLine StateLine(const QuestState state) {
    switch (state) {
    case QuestState::Locked: return UiLine::QuestLocked;
    case QuestState::Open: return UiLine::QuestOpen;
    case QuestState::Accepted: return UiLine::QuestAccepted;
    case QuestState::Ready: return UiLine::QuestReady;
    case QuestState::Done: return UiLine::QuestDone;
    }
    return UiLine::QuestLocked;
}

Ui::UiListItem RowOf(const QuestMoment& moment, const present::UiLines& lines, const Entry& entry, const bool doneTab, const bool picked) {
    std::string note;
    switch (entry.status.state) {
    case QuestState::Locked: break;
    case QuestState::Open: note = AsksText(moment, lines, *entry.quest); break;
    case QuestState::Accepted:
    case QuestState::Ready: note = ProgressText(lines, entry); break;
    case QuestState::Done: note = doneTab ? AsksText(moment, lines, *entry.quest) : Tell(lines, UiLine::QuestGiven); break;
    }
    const bool quiet = !picked && (entry.status.state == QuestState::Locked || entry.status.state == QuestState::Done);
    Ui::UiListItem item;
    item.fields["name"] = entry.quest->name.text;
    item.fields["note"] = std::move(note);
    item.fields["state"] = Tell(lines, StateLine(entry.status.state));
    item.fields["picked"] = picked;
    item.fields["quiet"] = quiet;
    item.fields["loud"] = !quiet;
    item.fields["ready"] = entry.status.state == QuestState::Ready;
    item.fields["waits"] = entry.status.state != QuestState::Ready;
    item.fields["going"] = entry.status.state == QuestState::Accepted;
    return item;
}

// Whether the player wears one of these with something in it, which is why it does not count.
bool WearsFull(const InventorySnapshot& inventory, const std::string_view item) {
    return inventory.own && std::ranges::any_of(inventory.own->slots, [&](const InventorySlotSnapshot& slot) {
        return slot.item && slot.item->item == item && slot.item->holds;
    });
}

Ui::UiListItem GoalOf(const QuestMoment& moment, const present::UiLines& lines, const Entry& entry, const std::size_t at) {
    const QuestObjective& goal = entry.quest->objectives[at];
    const QuestCount& have = entry.status.have[at];
    const bool done = entry.status.state == QuestState::Done;
    const bool enough = done || Have(have) >= goal.count;
    const bool locked = entry.status.state == QuestState::Locked;
    std::string where;
    if (done) {
        where = Tell(lines, UiLine::QuestHandedOver);
    } else if (!locked && !enough && WearsFull(moment.inventory, goal.item)) {
        where = Tell(lines, UiLine::QuestWornFull);
    } else if (!locked) {
        where = Tell(lines, UiLine::QuestWhere, {{"carried", Text(have.carried)}, {"stashed", Text(have.stashed)}});
    }
    Ui::UiListItem item;
    item.fields["name"] = NameOfItem(moment.tables, goal.item);
    item.fields["where"] = std::move(where);
    item.fields["count"] = locked ? Tell(lines, UiLine::QuestAsked, {{"count", Text(goal.count)}})
                                  : Tell(lines, UiLine::QuestHave, {{"have", Text(done ? goal.count : Have(have))}, {"count", Text(goal.count)}});
    item.fields["met"] = !locked && enough;
    item.fields["unmet"] = locked || !enough;
    return item;
}

// A name within a sentence: past so many letters, cut and "…" in place of the rest.
std::string Shortened(const std::string& name, const std::uint32_t letters) {
    std::uint32_t seen = 0;
    for (std::size_t at = 0; letters != 0 && at < name.size(); ++at) {
        const bool begins = (static_cast<unsigned char>(name[at]) & 0xC0U) != 0x80U;
        if (begins && ++seen > letters) return name.substr(0, at) + "…";
    }
    return name;
}

// One at a time, the first of these that there is: the save; one accepted just now; that none is delivered here, or this one is
// on its way; what the last press came to; what the quest waits for; what it is short of.
Sentence SentenceOf(const QuestMoment& moment, const present::UiLines& lines, const present::QuestPageSettings& settings, const QuestPageState& state,
                    const std::vector<Entry>& entries, const Entry& entry) {
    if (!moment.unread.empty()) return {moment.unread, Tone::Bad};
    const QuestResult* result = state.result && state.result->quest == entry.quest->id ? &*state.result : nullptr;
    const Sentence said = result != nullptr ? Sentence{result->text, result->good ? Tone::Good : Tone::Bad} : Sentence{};
    if (result != nullptr && result->accepted) return said;
    const bool accepted = entry.status.state == QuestState::Accepted || entry.status.state == QuestState::Ready;
    if (accepted && !moment.delivers) return {Tell(lines, UiLine::QuestNotHere), Tone::Bad};
    if (moment.onItsWay && moment.onItsWay->quest == entry.quest->id) return {Tell(lines, UiLine::QuestHanding), Tone::Quiet};
    if (result != nullptr) return said;
    switch (entry.status.state) {
    case QuestState::Open:
    case QuestState::Ready:
    case QuestState::Done: return {};
    case QuestState::Locked: {
        const auto first = std::ranges::find_if(entries, [&](const Entry& each) {
            return each.status.state != QuestState::Done && std::ranges::find(entry.quest->after, each.quest->id) != entry.quest->after.end();
        });
        if (first == entries.end()) return {};
        return {Tell(lines, UiLine::QuestAfter, {{"quest", Shortened(first->quest->name.text, settings.nameLetters)}}), Tone::Quiet};
    }
    case QuestState::Accepted: {
        std::vector<std::uint32_t> missing;
        for (std::size_t i = 0; i < entry.quest->objectives.size(); ++i) {
            const std::uint32_t asked = entry.quest->objectives[i].count;
            missing.push_back(asked - static_cast<std::uint32_t>(std::min<std::uint64_t>(asked, Have(entry.status.have[i]))));
        }
        return {ShortText(lines, moment.tables, *entry.quest, missing), Tone::Quiet};
    }
    }
    return {};
}

Tone ToneOfState(const QuestState state) {
    if (state == QuestState::Ready || state == QuestState::Done) return Tone::Good;
    return state == QuestState::Accepted ? Tone::Plain : Tone::Quiet;
}

} // namespace

QuestPage QuestPageOf(const QuestMoment& moment, const present::UiLines& lines, const present::QuestPageSettings& settings, const QuestPageState& state) {
    QuestPage page;
    Ui::UiBindings& bindings = page.bindings;
    const std::vector<Entry> entries = EntriesOf(moment);
    std::vector<const Entry*> shown;
    std::size_t going = 0;
    std::size_t ready = 0;
    for (const Entry& entry : entries) {
        going += entry.status.state == QuestState::Accepted ? 1 : 0;
        ready += entry.status.state == QuestState::Ready ? 1 : 0;
        const bool done = entry.status.state == QuestState::Done &&
                          (state.done || std::ranges::find(state.delivered, entry.quest->id) == state.delivered.end());
        if (done != state.done) continue;
        shown.push_back(&entry);
        page.list.push_back(entry.quest->id);
        if (entry.quest->id == state.selected) page.selected = page.list.size() - 1;
    }
    if (!page.selected && !shown.empty()) page.selected = 0;
    page.first = page.selected.value_or(0) / kQuestRows * kQuestRows;

    bindings.Set("any", !entries.empty());
    bindings.Set("tab", std::string(state.done ? "done" : "todo"));
    bindings.Set("tally", entries.empty() ? std::string() : Tell(lines, UiLine::QuestTally, {{"going", Text(going)}, {"ready", Text(ready)}}));
    Ui::UiList rows;
    for (std::size_t row = 0; row < kQuestRows; ++row) {
        const std::size_t at = page.first + row;
        bindings.Set("row_" + Text(row), at < shown.size());
        if (at < shown.size()) rows.items.push_back(RowOf(moment, lines, *shown[at], state.done, at == page.selected));
    }
    bindings.Set("rows", std::move(rows));
    SetPages(bindings, "list", page.first / kQuestRows, PageCount(shown.size(), kQuestRows));

    const Entry* picked = page.selected ? shown[*page.selected] : nullptr;
    const QuestState stands = picked != nullptr ? picked->status.state : QuestState::Locked;
    const bool usable = picked != nullptr && moment.unread.empty();
    const bool goes = picked != nullptr && moment.onItsWay && moment.onItsWay->quest == picked->quest->id;
    if (usable && stands == QuestState::Open) page.button = QuestButton::Accept;
    if (usable && stands == QuestState::Ready && moment.delivers && !goes) page.button = QuestButton::Deliver;

    InventoryPageState turned;
    turned.packPage = state.packPage;
    const InventoryCells cells = CellsOf(moment.inventory, lines, settings.layout, turned);
    page.packPages = cells.Of(InventoryList::Pack).pages;
    SetOwnSlots(bindings, cells, !moment.inventory.worn.empty());

    bindings.Set("picked", picked != nullptr);
    bindings.Set("empty", picked == nullptr);
    bindings.Set("empty_text", Tell(lines, entries.empty() ? UiLine::QuestNone : state.done ? UiLine::QuestNoneDone : UiLine::QuestAllDone));
    bindings.Set("button_shown", picked != nullptr && !state.done);
    bindings.Set("button", std::string(stands == QuestState::Locked || stands == QuestState::Open ? "accept" : "deliver"));
    bindings.Set("button_on", page.button != QuestButton::Nothing);
    bindings.Set("name", picked != nullptr ? picked->quest->name.text : std::string());
    bindings.Set("text", picked != nullptr ? picked->quest->text.text : std::string());
    bindings.Set("state", picked != nullptr ? Tell(lines, StateLine(stands)) : std::string());
    bindings.Set("state_tone", ToneName(ToneOfState(stands)));
    Ui::UiList goals;
    const std::size_t asked = picked != nullptr ? picked->quest->objectives.size() : 0;
    page.goalPages = static_cast<std::uint32_t>(PageCount(asked, kQuestGoalRows));
    const std::uint32_t goalPage = std::min(state.goalPage, page.goalPages - 1);
    for (std::size_t i = goalPage * kQuestGoalRows; i < std::min(asked, (goalPage + 1) * kQuestGoalRows); ++i) {
        goals.items.push_back(GoalOf(moment, lines, *picked, i));
    }
    bindings.Set("goals", std::move(goals));
    SetPages(bindings, "goals", goalPage, page.goalPages);
    // The reward stands under the objectives: lower where there is a third.
    bindings.Set("three", asked >= kQuestGoalRows);
    bindings.Set("two", asked < kQuestGoalRows);
    Ui::UiList reward;
    for (std::string& text : picked != nullptr ? RewardTexts(lines, moment.tables, *picked->quest) : std::vector<std::string>{}) {
        Ui::UiListItem item;
        item.fields["text"] = std::move(text);
        reward.items.push_back(std::move(item));
    }
    bindings.Set("reward", std::move(reward));
    bindings.Set("reward_where", Tell(lines, stands == QuestState::Done ? UiLine::QuestRewardWent : UiLine::QuestRewardGoes));
    SetSaid(bindings, picked != nullptr && !state.done ? SentenceOf(moment, lines, settings, state, entries, *picked) : Sentence{});
    return page;
}

} // namespace object_fps_pvp::client
