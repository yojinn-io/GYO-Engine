#include "object_fps_pvp/client/Quests.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "world/ContentText.hpp"
#include "world/ItemContentFields.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace PW = object_fps_pvp::world;

namespace {

std::string ReadId(const Json::Value& value, const std::string& what) {
    std::string id = data::String(value, what);
    if (id.empty() || id.size() > sim::kMaxContentIdBytes) throw std::runtime_error(what + " is not 1 to " + std::to_string(sim::kMaxContentIdBytes) + " bytes");
    return id;
}

std::string ReadWords(const Json::ObjectView& object, const std::string_view key, const std::string& what) {
    std::string words = data::String(data::Member(object, key), what);
    if (words.empty()) throw std::runtime_error(what + " is empty");
    return words;
}

sim::ItemLine ReadLine(const Json::ObjectView& quest, const std::string_view key) {
    const std::string name(key);
    const auto object = data::AsObject(data::Member(quest, key), name);
    data::OnlyMembers(object, {"line", "text"}, name);
    return sim::ItemLine{ReadWords(object, "line", name + ".line"), ReadWords(object, "text", name + ".text")};
}

// The list is a view into the document, not into the arguments. GCC cannot tell: given a temporary std::string it warns
// that the view dangles (-Wdangling-reference), so what is a string_view.
Json::ArrayView ReadList(const Json::ObjectView& object, const std::string_view key, const std::string_view what) {
    const auto list = data::Member(object, key).AsArray();
    if (!list) throw std::runtime_error(std::string(what) + " is not an array");
    return list.value();
}

QuestObjective ReadObjective(const Json::Value& value, const PW::ItemTables& tables, const std::string& at) {
    const auto object = data::AsObject(value, at);
    data::OnlyMembers(object, {"id", "deliver"}, at);
    QuestObjective objective;
    objective.id = ReadId(data::Member(object, "id"), at + ".id");
    const auto deliver = data::AsObject(data::Member(object, "deliver"), at + ".deliver");
    data::OnlyMembers(deliver, {"item", "count"}, at + ".deliver");
    objective.item = data::String(data::Member(deliver, "item"), at + ".deliver.item");
    if (!PW::FindItem(tables, objective.item)) throw std::runtime_error(at + ".deliver.item '" + objective.item + "' is in no item table");
    objective.count = data::Unsigned32(data::Member(deliver, "count"), at + ".deliver.count");
    if (objective.count == 0) throw std::runtime_error(at + ".deliver.count is 0");
    return objective;
}

std::vector<QuestObjective> ReadObjectives(const Json::ObjectView& quest, const PW::ItemTables& tables) {
    std::vector<QuestObjective> objectives;
    for (const auto value : ReadList(quest, "objectives", "objectives")) {
        QuestObjective read = ReadObjective(value, tables, "objectives[" + std::to_string(objectives.size()) + "]");
        for (const QuestObjective& other : objectives) {
            if (other.id == read.id) throw std::runtime_error("two objectives have the id '" + read.id + "'");
            // One item would count for both.
            if (other.item == read.item) throw std::runtime_error("two objectives ask for '" + read.item + "'");
        }
        objectives.push_back(std::move(read));
    }
    if (objectives.empty()) throw std::runtime_error("objectives is empty");
    return objectives;
}

// What a reward's item is read against (world::ItemContentFields).
struct RewardTables final {
    PW::ItemTables items;
};

std::vector<StashedItem> ReadReward(const Json::ObjectView& quest, const PW::ItemTables& tables) {
    const auto reward = data::AsObject(data::Member(quest, "reward"), "reward");
    data::OnlyMembers(reward, {"items"}, "reward");
    static const auto fields = PW::ItemContentFields<PW::PickupContent, RewardTables>();
    std::vector<StashedItem> items;
    for (const auto item : ReadList(reward, "items", "reward.items")) {
        const std::string at = "reward.items[" + std::to_string(items.size()) + "]";
        const PW::PickupContent content = fields.Read(data::AsObject(item, at), RewardTables{tables}, at, at + ".");
        items.push_back(StashedItem{tables.items[content.definition].id, content.rounds, content.count});
    }
    if (items.empty()) throw std::runtime_error("reward.items is empty");
    return items;
}

// What is wrong with the quests before a quest (empty: nothing): one that is not there, or the quest itself again.
std::string AfterProblem(const QuestContent& content, const Quest& quest) {
    for (const std::string& id : quest.after) {
        if (content.Find(id) == nullptr) return "after names '" + id + "', which is no quest";
    }
    std::vector<std::string> before = quest.after;  // every quest before it, near ones first; grows as it is walked
    for (std::size_t i = 0; i < before.size(); ++i) {
        if (before[i] == quest.id) return "after goes round to the quest itself: it could never be accepted";
        const Quest* next = content.Find(before[i]);
        if (next == nullptr) continue;  // said of the quest that names it
        for (const std::string& id : next->after) {
            if (std::find(before.begin(), before.end(), id) == before.end()) before.push_back(id);
        }
    }
    return {};
}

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

const Quest* QuestContent::Find(const std::string_view id) const {
    const auto found = std::find_if(quests.begin(), quests.end(), [&](const Quest& quest) { return quest.id == id; });
    return found == quests.end() ? nullptr : &*found;
}

std::optional<Quest> ParseQuest(const std::string_view text, const PW::ItemTables& tables, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the quest");
        data::OnlyMembers(json, {"version", "id", "name", "text", "after", "objectives", "reward"}, "the quest");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        Quest quest;
        quest.id = ReadId(data::Member(json, "id"), "id");
        quest.name = ReadLine(json, "name");
        quest.text = ReadLine(json, "text");
        for (const auto id : ReadList(json, "after", "after")) quest.after.push_back(ReadId(id, "after[" + std::to_string(quest.after.size()) + "]"));
        quest.objectives = ReadObjectives(json, tables);
        quest.reward = ReadReward(json, tables);
        return quest;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<QuestContent> LoadQuests(const std::string& root, const PW::ItemTables& tables, std::string& error) {
    error.clear();
    GYO::Engine::IO::FS::NativeFileSystem fs;
    const std::string folder = root + "/quests/";
    auto listText = PW::ReadContentText(fs, folder + "quests.json", error);
    if (!listText) return std::nullopt;
    std::vector<std::string> list;
    try {
        const auto document = data::ParseDocument(*listText);
        const auto json = data::AsObject(document.Root(), "the quest list");
        data::OnlyMembers(json, {"version", "quests"}, "the quest list");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        for (const auto file : ReadList(json, "quests", "quests")) list.push_back(data::ContentPath(file, "a quest file"));
        if (list.empty()) throw std::runtime_error("the list names no quest");
    } catch (const std::exception& exception) {
        error = folder + "quests.json: " + exception.what();
        return std::nullopt;
    }
    QuestContent content;
    for (const std::string& name : list) {
        const std::string path = folder + name;
        auto text = PW::ReadContentText(fs, path, error);
        if (!text) return std::nullopt;
        auto quest = ParseQuest(*text, tables, error);
        if (!quest) {
            error = path + ": " + error;
            return std::nullopt;
        }
        if (content.Find(quest->id) != nullptr) {
            error = path + ": another quest has the id '" + quest->id + "'";
            return std::nullopt;
        }
        content.quests.push_back(std::move(*quest));
    }
    for (std::size_t i = 0; i < content.quests.size(); ++i) {
        if (std::string problem = AfterProblem(content, content.quests[i]); !problem.empty()) {
            error = folder + list[i] + ": " + problem;
            return std::nullopt;
        }
    }
    return content;
}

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
    save.stash.insert(save.stash.end(), quest.reward.begin(), quest.reward.end());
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
