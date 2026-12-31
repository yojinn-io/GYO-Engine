#include "object_fps_pvp/client/QuestView.hpp"

#include "client/ListRows.hpp"
#include "object_fps_pvp/world/Carried.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>
#include <utility>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;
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
    const std::vector<CarriedPieces> carried = CarriedPiecesOf(moment.inventory, moment.tables, moment.handSlot);
    std::vector<Entry> entries;
    for (const Quest& quest : moment.quests.quests) {
        QuestStatus status = StatusOf(quest, moment.save, carried, moment.tables);
        const bool goes = moment.onItsWay && moment.onItsWay->quest == quest.id && moment.onItsWay->have.size() == quest.objectives.size();
        if (goes) status = {.state = QuestState::Ready, .have = moment.onItsWay->have, .takesCarried = moment.onItsWay->parts};
        entries.push_back({&quest, std::move(status)});
    }
    return entries;
}

// An id not in the table, the id itself (as present::ItemName).
std::string NameOf(const QuestMoment& moment, const std::string_view item) {
    const std::optional<std::uint32_t> at = PW::FindItem(moment.tables, item);
    return at ? moment.tables.items[*at].name.text : std::string(item);
}

// What a quest asks for, in a word: its first objective, and how many more.
std::string AsksText(const QuestMoment& moment, const present::UiLines& lines, const Quest& quest) {
    const QuestObjective& first = quest.objectives.front();
    std::string text = Tell(lines, UiLine::QuestTimes, {{"item", NameOf(moment, first.item)}, {"count", Text(first.count)}});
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
    item.fields["name"] = NameOf(moment, goal.item);
    item.fields["where"] = std::move(where);
    item.fields["count"] = locked ? Tell(lines, UiLine::QuestAsked, {{"count", Text(goal.count)}})
                                  : Tell(lines, UiLine::QuestHave, {{"have", Text(done ? goal.count : Have(have))}, {"count", Text(goal.count)}});
    item.fields["met"] = !locked && enough;
    item.fields["unmet"] = locked || !enough;
    return item;
}

std::string RewardText(const QuestMoment& moment, const present::UiLines& lines, const PW::QuestReward& given) {
    std::string name = NameOf(moment, given.item);
    if (given.rounds != 0) return Tell(lines, UiLine::QuestRounds, {{"item", std::move(name)}, {"rounds", Text(given.rounds)}});
    if (given.count != 0) return Tell(lines, UiLine::QuestTimes, {{"item", std::move(name)}, {"count", Text(given.count)}});
    return name;
}
Ui::UiList RewardOf(const QuestMoment& moment, const present::UiLines& lines, const Quest& quest) {
    const std::size_t told = quest.reward.size() > kQuestRewardRows ? kQuestRewardRows - 1 : quest.reward.size();
    Ui::UiList list;
    const auto add = [&](std::string text) {
        Ui::UiListItem item;
        item.fields["text"] = std::move(text);
        list.items.push_back(std::move(item));
    };
    for (std::size_t i = 0; i < told; ++i) add(RewardText(moment, lines, quest.reward[i]));
    if (told < quest.reward.size()) add(Tell(lines, UiLine::QuestMore, {{"count", Text(quest.reward.size() - told)}}));
    return list;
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

// The sentence over the button, and how it is meant.
enum class Tone : std::uint8_t { Plain, Quiet, Good, Bad };
std::string_view NameOf(const Tone tone) {
    switch (tone) {
    case Tone::Plain: return "plain";
    case Tone::Quiet: return "quiet";
    case Tone::Good: return "good";
    case Tone::Bad: return "bad";
    }
    return "plain";
}
struct Sentence final {
    std::string text;
    Tone tone = Tone::Plain;
};

// How many a delivery takes from where: what is carried goes first.
std::string GivesText(const present::UiLines& lines, const Entry& entry) {
    std::uint64_t carried = 0;
    std::uint64_t stashed = 0;
    for (std::size_t i = 0; i < entry.quest->objectives.size(); ++i) {
        const std::uint64_t asked = entry.quest->objectives[i].count;
        const std::uint64_t first = std::min(asked, entry.status.have[i].carried);
        carried += first;
        stashed += asked - first;
    }
    if (stashed == 0) return Tell(lines, UiLine::QuestGivesCarried, {{"carried", Text(carried)}});
    if (carried == 0) return Tell(lines, UiLine::QuestGivesStashed, {{"stashed", Text(stashed)}});
    return Tell(lines, UiLine::QuestGivesBoth, {{"carried", Text(carried)}, {"stashed", Text(stashed)}});
}

// One at a time, the first of these that there is: the save; one accepted just now; what holds a delivery up; what the last
// press came to; what the quest waits for; what a delivery takes.
Sentence SentenceOf(const QuestMoment& moment, const present::UiLines& lines, const present::QuestPageSettings& settings, const QuestPageState& state,
                    const std::vector<Entry>& entries, const Entry& entry) {
    if (!moment.unread.empty()) return {moment.unread, Tone::Bad};
    const QuestResult* result = state.result && state.result->quest == entry.quest->id ? &*state.result : nullptr;
    const Sentence said = result != nullptr ? Sentence{result->text, result->good ? Tone::Good : Tone::Bad} : Sentence{};
    if (result != nullptr && result->accepted) return said;
    const bool accepted = entry.status.state == QuestState::Accepted || entry.status.state == QuestState::Ready;
    if (accepted && !moment.held.empty()) return {moment.held, Tone::Bad};
    if (result != nullptr) return said;
    switch (entry.status.state) {
    case QuestState::Open:
    case QuestState::Done: return {};
    case QuestState::Locked: {
        const auto first = std::ranges::find_if(entries, [&](const Entry& each) {
            return each.status.state != QuestState::Done && std::ranges::find(entry.quest->after, each.quest->id) != entry.quest->after.end();
        });
        if (first == entries.end()) return {};
        return {Tell(lines, UiLine::QuestAfter, {{"quest", Shortened(first->quest->name.text, settings.nameLetters)}}), Tone::Quiet};
    }
    case QuestState::Accepted: {
        std::uint64_t missing = 0;
        for (std::size_t i = 0; i < entry.quest->objectives.size(); ++i) {
            const std::uint64_t asked = entry.quest->objectives[i].count;
            missing += asked - std::min(asked, Have(entry.status.have[i]));
        }
        return {Tell(lines, UiLine::QuestShort, {{"count", Text(missing)}}), Tone::Quiet};
    }
    case QuestState::Ready: return {GivesText(lines, entry), Tone::Plain};
    }
    return {};
}

std::string_view ToneOfState(const QuestState state) {
    if (state == QuestState::Ready || state == QuestState::Done) return NameOf(Tone::Good);
    return NameOf(state == QuestState::Accepted ? Tone::Plain : Tone::Quiet);
}

// "page / pages", where there is more than one.
void SetPages(Ui::UiBindings& bindings, const std::string& name, const std::size_t page, const std::size_t pages) {
    bindings.Set(name + "_paged", pages > 1);
    bindings.Set(name + "_page", Text(page + 1) + " / " + Text(pages));
}

// The player's slots, those a delivery takes from marked: whole, or with what stays of a stack.
InventoryCells SlotsOf(const QuestMoment& moment, const present::UiLines& lines, const present::QuestPageSettings& settings, const QuestPageState& state,
                       const std::span<const PW::ItemPart> takes) {
    InventoryPageState shown;
    shown.packPage = state.packPage;
    InventoryCells cells = CellsOf(moment.inventory, lines, settings.layout, shown);
    for (InventoryCells::List& list : cells.lists) {
        for (std::size_t i = 0; i < list.rows.size(); ++i) {
            const std::optional<InventoryItemSnapshot>& in = list.rows[i].item;
            const auto taken = !in ? takes.end() : std::ranges::find(takes, in->id, &PW::ItemPart::item);
            const bool handed = taken != takes.end();
            const std::uint32_t had = in ? in->count.value_or(0) : 0;
            const bool part = handed && taken->count != 0 && taken->count < had;
            auto& fields = list.list.items[i].fields;
            fields["handed"] = handed;
            fields["whole"] = !part;
            fields["part"] = part;
            fields["left"] = part ? Tell(lines, UiLine::QuestLeft, {{"count", Text(had - taken->count)}}) : std::string();
        }
    }
    return cells;
}

void SetSlots(QuestPage& page, const InventoryCells& cells, const bool pack) {
    constexpr std::array<std::pair<InventoryList, std::string_view>, 4> kLists{
        {{InventoryList::Weapon, "weapons"}, {InventoryList::Gear, "gear"}, {InventoryList::Pocket, "pockets"}, {InventoryList::Pack, "pack"}}};
    for (const auto& [list, name] : kLists) page.bindings.Set(std::string(name), cells.Of(list).list);
    page.packPages = cells.Of(InventoryList::Pack).pages;
    SetPages(page.bindings, "pack", cells.Of(InventoryList::Pack).page, page.packPages);
    page.bindings.Set("pack_none", !pack);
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
    if (usable && stands == QuestState::Open) page.button = QuestButton::Accept;
    if (usable && stands == QuestState::Ready && moment.held.empty() && !moment.busy) page.button = QuestButton::Deliver;
    const bool goes = picked != nullptr && moment.onItsWay && moment.onItsWay->quest == picked->quest->id;
    const bool marked = page.button == QuestButton::Deliver || goes;
    SetSlots(page, SlotsOf(moment, lines, settings, state, marked ? std::span<const PW::ItemPart>(picked->status.takesCarried) : std::span<const PW::ItemPart>()),
             !moment.inventory.worn.empty());

    bindings.Set("picked", picked != nullptr);
    bindings.Set("empty", picked == nullptr);
    bindings.Set("empty_text", Tell(lines, entries.empty() ? UiLine::QuestNone : state.done ? UiLine::QuestNoneDone : UiLine::QuestAllDone));
    bindings.Set("button_shown", picked != nullptr && !state.done);
    bindings.Set("button", std::string(stands == QuestState::Locked || stands == QuestState::Open ? "accept" : "deliver"));
    bindings.Set("button_on", page.button != QuestButton::Nothing);
    bindings.Set("name", picked != nullptr ? picked->quest->name.text : std::string());
    bindings.Set("text", picked != nullptr ? picked->quest->text.text : std::string());
    bindings.Set("state", picked != nullptr ? Tell(lines, StateLine(stands)) : std::string());
    bindings.Set("state_tone", std::string(ToneOfState(stands)));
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
    bindings.Set("reward", picked != nullptr ? RewardOf(moment, lines, *picked->quest) : Ui::UiList{});
    bindings.Set("reward_where", Tell(lines, stands == QuestState::Done ? UiLine::QuestRewardWent : UiLine::QuestRewardGoes));
    const Sentence sentence = picked != nullptr && !state.done ? SentenceOf(moment, lines, settings, state, entries, *picked) : Sentence{};
    bindings.Set("said", sentence.text);
    bindings.Set("said_tone", std::string(NameOf(sentence.tone)));
    return page;
}

} // namespace object_fps_pvp::client
