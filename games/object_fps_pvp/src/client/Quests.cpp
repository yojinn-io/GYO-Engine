#include "object_fps_pvp/client/Quests.hpp"

#include "object_fps_pvp/world/Carried.hpp"

#include <algorithm>
#include <functional>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace PW = object_fps_pvp::world;

namespace {

const SaveQuest* FindKept(const PlayerSave& save, const std::string_view id) {
    const auto found = std::find_if(save.quests.begin(), save.quests.end(), [&](const SaveQuest& kept) { return kept.id == id; });
    return found == save.quests.end() ? nullptr : &*found;
}

bool IsDone(const PlayerSave& save, const std::string_view id) {
    const SaveQuest* kept = FindKept(save, id);
    return kept != nullptr && kept->done;
}

bool IsLocked(const PlayerSave& save, const Quest& quest) {
    return !std::all_of(quest.after.begin(), quest.after.end(), [&](const std::string& id) { return IsDone(save, id); });
}

// How many of the item id this one is, itself alone (StatusOf's rule): 0 when it does not count.
template <class Item>
std::uint32_t PiecesOf(const PW::ItemTables& tables, const Item& item, const std::string_view id) {
    if (item.item != id || !item.contents.empty()) return 0;
    const std::optional<std::uint32_t> definition = PW::FindItem(tables, id);
    std::string reason;
    if (!definition || !PW::PlanInstance(tables, *definition, item.rounds, item.count, reason)) return 0;
    return std::max<std::uint32_t>(item.count, 1);
}

// ... and of all of a list, inside its containers too.
template <class Item>
std::uint64_t PiecesIn(const PW::ItemTables& tables, const std::vector<Item>& items, const std::string_view id) {
    std::uint64_t pieces = 0;
    for (const Item& item : items) pieces += PiecesOf(tables, item, id) + PiecesIn(tables, item.contents, id);
    return pieces;
}

// Takes what the objectives still ask for (left, by their order) out of a list. One walk for all of them, each item
// judged before anything inside it is taken: what counted as it was is what goes, whatever the objectives' order. A
// container emptied by one objective would otherwise count for the next.
template <class Item>
void TakePieces(const PW::ItemTables& tables, std::vector<Item>& items, const std::vector<QuestObjective>& objectives, std::vector<std::uint32_t>& left) {
    for (auto item = items.begin(); item != items.end();) {
        std::uint32_t pieces = 0;
        std::uint32_t taken = 0;
        for (std::size_t i = 0; i < objectives.size(); ++i) {
            if (item->item != objectives[i].item) continue;
            pieces = PiecesOf(tables, *item, objectives[i].item);
            taken = std::min(pieces, left[i]);
            left[i] -= taken;
        }
        TakePieces(tables, item->contents, objectives, left);
        if (taken != 0 && taken == pieces) {
            item = items.erase(item);
            continue;
        }
        // Part of a stack: any other item is one piece.
        if (taken != 0) item->count -= taken;
        ++item;
    }
}

std::vector<std::uint64_t> HaveOf(const Quest& quest, const PlayerSave& save, const PW::ItemTables& tables) {
    std::vector<std::uint64_t> have;
    for (const QuestObjective& objective : quest.objectives) {
        have.push_back(PiecesIn(tables, save.body.items, objective.item) + PiecesIn(tables, save.stash, objective.item));
    }
    return have;
}

bool AllThere(const Quest& quest, const std::vector<std::uint64_t>& have) {
    for (std::size_t i = 0; i < quest.objectives.size(); ++i) {
        if (have[i] < quest.objectives[i].count) return false;
    }
    return true;
}

Base::Result<std::optional<QuestRefusal>, SaveFailure> DoInSave(const std::string& path,
                                                                const std::function<std::optional<QuestRefusal>(PlayerSave&)>& act) {
    std::optional<QuestRefusal> refused;
    auto written = RewriteSaveIf(path, [&](PlayerSave& save) {
        refused = act(save);
        return !refused;
    });
    if (!written) return Base::Err(std::move(written).error());
    return refused;
}

} // namespace

QuestStatus StatusOf(const Quest& quest, const PlayerSave& save, const PW::ItemTables& tables) {
    QuestStatus status{QuestState::Open, HaveOf(quest, save, tables)};
    if (const SaveQuest* kept = FindKept(save, quest.id)) {
        status.state = kept->done ? QuestState::Done : AllThere(quest, status.have) ? QuestState::Ready : QuestState::Accepted;
    } else if (IsLocked(save, quest)) {
        status.state = QuestState::Locked;
    }
    return status;
}

std::optional<QuestRefusal> AcceptQuest(PlayerSave& save, const Quest& quest) {
    if (const SaveQuest* kept = FindKept(save, quest.id)) return kept->done ? QuestRefusal::Done : QuestRefusal::Accepted;
    if (IsLocked(save, quest)) return QuestRefusal::Locked;
    save.quests.push_back(SaveQuest{quest.id, false});
    return std::nullopt;
}

std::optional<QuestRefusal> DeliverQuest(PlayerSave& save, const PW::ItemTables& tables, const Quest& quest) {
    const auto kept = std::find_if(save.quests.begin(), save.quests.end(), [&](const SaveQuest& each) { return each.id == quest.id; });
    if (kept == save.quests.end()) return QuestRefusal::NotAccepted;
    if (kept->done) return QuestRefusal::Done;
    if (Unsettled(save)) return QuestRefusal::Unsettled;
    if (!AllThere(quest, HaveOf(quest, save, tables))) return QuestRefusal::Short;
    std::vector<std::uint32_t> left;
    for (const QuestObjective& objective : quest.objectives) left.push_back(objective.count);
    TakePieces(tables, save.body.items, quest.objectives, left);
    TakePieces(tables, save.stash, quest.objectives, left);
    for (const PW::QuestReward& given : quest.reward) save.stash.push_back(StashedItem{given.item, given.rounds, given.count});
    kept->done = true;
    return std::nullopt;
}

Base::Result<std::optional<QuestRefusal>, SaveFailure> AcceptQuestInSave(const std::string& path, const Quest& quest) {
    return DoInSave(path, [&](PlayerSave& save) { return AcceptQuest(save, quest); });
}

Base::Result<std::optional<QuestRefusal>, SaveFailure> DeliverQuestInSave(const std::string& path, const PW::ItemTables& tables, const Quest& quest) {
    return DoInSave(path, [&](PlayerSave& save) { return DeliverQuest(save, tables, quest); });
}

} // namespace object_fps_pvp::client
