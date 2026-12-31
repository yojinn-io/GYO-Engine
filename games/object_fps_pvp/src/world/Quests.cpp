#include "object_fps_pvp/world/Quests.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "world/ContentLists.hpp"
#include "world/ContentReading.hpp"
#include "world/ItemContentFields.hpp"
#include "world/Records.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::world {

namespace {

// A quest as its file has it.
struct DeliverFields final {
    std::uint32_t definition = 0;
    std::uint32_t count = 0;
};
struct ObjectiveFields final {
    std::string id;
    DeliverFields deliver;
};
struct RewardFields final {
    std::vector<PickupContent> items;
};
struct QuestFields final {
    std::string id;
    sim::ItemLine name;
    sim::ItemLine text;
    std::vector<std::string> after;
    std::vector<ObjectiveFields> objectives;
    RewardFields reward;
};

struct QuestFileTables final {
    ItemTables items;
};
template <typename Fields>
using Table = data::FieldTable<Fields, QuestFileTables>;

const Table<QuestFields>& FileFields() {
    static const Table<QuestFields> table = [] {
        // An object of its own: what else a quest may ask for is written beside it, by another name.
        const auto deliver = Table<DeliverFields>()
                                 .Reference("item", &DeliverFields::definition, {"アイテム", "Item"}, sim::ItemFiles(),
                                            [](const std::string& id, const std::string& at, const QuestFileTables& tables) {
                                                const std::optional<std::uint32_t> definition = FindItem(tables.items, id);
                                                if (!definition) throw std::runtime_error(at + " '" + id + "' is no item's id");
                                                return *definition;
                                            })
                                 .Help({"渡すアイテム。同じアイテムは、一つの依頼に一度だけ書けます", "The item to bring. A quest asks for one item only once"})
                                 .Integer("count", &DeliverFields::count, {"個数", "Count"}, 1, {.min = 1.0, .max = data::kMostUnsigned32})
                                 .Help({"全部でいくつ渡すか", "How many in all"});
        const auto objective = Table<ObjectiveFields>()
                                   .Id("id", &ObjectiveFields::id, {"ID", "Id"}, sim::kMaxContentIdBytes, "objective_1")
                                   .Group("deliver", &ObjectiveFields::deliver, {"渡す", "Hand over"}, deliver)
                                   .Help({"集めて渡す物と、その数", "What to bring, and how many"});
        const auto reward = Table<RewardFields>()
                                .List("items", &RewardFields::items, {"アイテム", "Items"},
                                      data::GroupElement({"アイテム", "Item"}, ItemContentFields<PickupContent, QuestFileTables>()), {.min = 1})
                                .Help({"全部いっしょに、倉庫に入ります", "All of these go to the stash"});
        // Whether there is such a quest is said once all of them are read: it may be listed later.
        const auto before = data::ReferenceElement<QuestFileTables>({"依頼", "Quest"}, QuestList(),
                                                                    [](const std::string& id, const std::string&, const QuestFileTables&) { return id; });
        return Table<QuestFields>()
            .Version(1)
            .Id("id", &QuestFields::id, {"ID", "Id"}, sim::kMaxContentIdBytes)
            .Line("name", &QuestFields::name, {"名前", "Name"}, {.line = "quest.{id}.name"})
            .Help({"依頼の名前。遊ぶ人に見せる言葉で書きます", "The name of the quest, in words for players"})
            .Line("text", &QuestFields::text, {"説明", "Description"}, {.line = "quest.{id}.text"})
            .Help({"何をする依頼かを、遊ぶ人に伝える文", "What players are told the quest is about"})
            .List("after", &QuestFields::after, {"先に終える依頼", "Quests to finish first"}, before, {})
            .Help({"これを全部終えると、この依頼を受けられます。空なら、はじめから受けられます", "It can be accepted once all of these are finished. Empty: from the start"})
            .List("objectives", &QuestFields::objectives, {"必要な物", "What it asks for"}, data::GroupElement({"必要な物", "Objective"}, objective),
                  {.min = 1, .unique = "id"})
            .Help({"全部そろえて渡すと、依頼が終わります", "Handing all of these over finishes it"})
            .Group("reward", &QuestFields::reward, {"報酬", "Reward"}, reward)
            .Help({"依頼を終えると受け取る物", "What is given for it"});
    }();
    return table;
}

Quest QuestOf(QuestFields read, const ItemTables& tables) {
    Quest quest{.id = std::move(read.id), .name = std::move(read.name), .text = std::move(read.text), .after = std::move(read.after), .objectives = {}, .reward = {}};
    for (ObjectiveFields& objective : read.objectives) {
        const sim::ItemDefinition& item = tables.items[objective.deliver.definition];
        // One item would count for both.
        if (std::ranges::find(quest.objectives, item.id, &QuestObjective::item) != quest.objectives.end()) {
            throw data::FieldRefused("objectives[" + std::to_string(quest.objectives.size()) + "].deliver.item", "the objectives ask for '" + item.id + "' twice",
                                     data::Words{"「" + item.name.text + "」はもう入っています。個数をまとめてください",
                                                 "\"" + item.name.text + "\" is asked for already: put the counts together"});
        }
        quest.objectives.push_back({std::move(objective.id), item.id, objective.deliver.count});
    }
    for (const PickupContent& item : read.reward.items) quest.reward.push_back({tables.items[item.definition].id, item.rounds, item.count});
    return quest;
}

std::optional<Quest> ReadQuest(const std::string_view text, const ItemTables& tables, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        return QuestOf(FileFields().Read(data::AsObject(document.Root(), "the quest"), {tables}, "the quest"), tables);
    });
}

// Whether the quest id is the quest from, or comes before it, near or far.
bool ComesBefore(const QuestContent& content, const std::string& id, const std::string& from) {
    std::vector<std::string> before{from};  // grows as it is walked
    for (std::size_t i = 0; i < before.size(); ++i) {
        if (before[i] == id) return true;
        const Quest* next = content.Find(before[i]);
        if (next == nullptr) continue;  // said of the quest that names it
        for (const std::string& each : next->after) {
            if (std::ranges::find(before, each) == before.end()) before.push_back(each);
        }
    }
    return false;
}

// Throws for the first of the quest's after that is no quest, or that comes after the quest itself; for one that is in a
// file that does not read, only when there is nothing the author can change here.
void CheckAfter(const QuestContent& content, const std::vector<UnreadRecord>& unread, const Quest& quest) {
    const auto at = [](const std::size_t i) { return "after[" + std::to_string(i) + "]"; };
    std::optional<data::NotRead> waits;
    for (std::size_t i = 0; i < quest.after.size(); ++i) {
        if (content.Find(quest.after[i]) != nullptr) continue;
        try {
            RefuseName(unread, quest.after[i], at(i) + " '" + quest.after[i] + "' is no quest's id");
        } catch (const data::NotRead& stopped) {
            if (!waits) waits = stopped;
        } catch (const std::runtime_error& missing) {
            throw data::FieldRefused(at(i), missing.what(), data::Words{"その依頼はありません", "There is no such quest"});
        }
    }
    for (std::size_t i = 0; i < quest.after.size(); ++i) {
        if (!ComesBefore(content, quest.id, quest.after[i])) continue;
        throw data::FieldRefused(at(i), at(i) + " goes round to the quest itself: it could never be accepted",
                                 data::Words{"この依頼に戻ってきます。これでは受けられません", "It comes back to this quest, which could never be accepted"});
    }
    if (waits) throw *waits;
}

} // namespace

data::RecordNote QuestRecord() {
    return {.files = QuestList(),
            .added = data::RecordNote::New{.file = "quests/{id}/quest.json", .type = "text", .id = "object_fps_pvp.quest.{id}"},
            .id = "id",
            .title = "name",
            .fields = FileFields().Notes()};
}

const Quest* QuestContent::Find(const std::string_view id) const {
    const auto found = std::ranges::find(quests, id, &Quest::id);
    return found == quests.end() ? nullptr : &*found;
}

std::optional<Quest> ParseQuest(const std::string_view text, const ItemTables& tables, std::string& error) {
    data::Refusal refusal;
    auto quest = ReadQuest(text, tables, refusal);
    error = std::move(refusal.detail);
    return quest;
}

QuestContent ReadQuests(ContentReading& reading, const ItemTables& tables, sim::LineTexts& lines) {
    QuestContent content;
    std::vector<std::pair<std::size_t, std::string>> right;  // so far: the place in the content, the file
    std::vector<UnreadRecord> unread;
    const auto files = reading.List(
        QuestList(), [](const std::string_view text, std::string& error) { return ParseFolders(text, "quests", "quest", error); });
    for (const ContentReading::File& file : files.value_or(std::vector<ContentReading::File>{})) {
        if (!file.text) {
            unread.push_back({.id = {}, .because = IndexOf(QuestList())});
            continue;
        }
        data::Refusal refusal;
        auto quest = ReadQuest(*file.text, tables, refusal);
        if (!quest) {
            unread.push_back({.id = IdOf(*file.text), .because = file.path});
            reading.Refuse(file.path, std::move(refusal));
            continue;
        }
        if (content.Find(quest->id) != nullptr) {
            reading.Refuse(file.path, {.member = "id",
                                       .message = data::Words{"同じIDの依頼があります", "Another quest has this id"},
                                       .detail = "another quest has the id '" + quest->id + "'"});
            continue;
        }
        auto wrong = lines.Add(quest->name.line, quest->name.text, "name");
        const auto after = lines.Add(quest->text.line, quest->text.text, "text");
        if (!wrong) wrong = after;
        if (wrong) {
            reading.Refuse(file.path, std::move(*wrong));
        } else {
            right.emplace_back(content.quests.size(), file.path);
        }
        content.quests.push_back(std::move(*quest));
    }
    for (const auto& [place, path] : right) {
        data::Refusal refusal;
        const auto checked = data::ReadOrRefuse(refusal, [&] {
            CheckAfter(content, unread, content.quests[place]);
            return true;
        });
        if (checked) {
            reading.Read(path);
        } else {
            reading.Refuse(path, std::move(refusal));
        }
    }
    return content;
}

std::optional<QuestContent> LoadQuests(const std::string& root, const GameContent& game, const MerchantContent& merchants, std::string& error) {
    ContentReading reading(root);
    sim::LineTexts lines = LinesOf(game);
    for (const Merchant& merchant : merchants.merchants) (void)AddLines(lines, merchant);
    QuestContent content = ReadQuests(reading, ItemTables{game.weapons, game.items}, lines);
    const std::vector<ContentProblem>& problems = reading.Result().problems;
    error = problems.empty() ? std::string() : problems.front().error;
    if (!problems.empty()) return std::nullopt;
    return content;
}

} // namespace object_fps_pvp::world
