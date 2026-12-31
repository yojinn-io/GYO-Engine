#include "object_fps_pvp/world/Expeditions.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "sim/Records.hpp"
#include "world/ContentLists.hpp"
#include "world/ContentReading.hpp"
#include "world/Records.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <variant>

namespace object_fps_pvp::world {

namespace {

// An expedition as its file has it. Whether what a leg names is installed is said once the maps and the rules are read.
struct ToLeave final {};
struct ToLeg final {
    std::uint32_t leg = 0;  // counted from 1
};
struct AfterFailureFields final {
    std::variant<ToLeave, ToLeg> to;
};
struct ExpeditionFields final {
    std::string id;
    std::string name;
    std::vector<ExpeditionFile::Leg> legs;
    AfterLast afterLast = AfterLast::Leave;
    AfterFailureFields afterFailure;
};

template <typename Fields>
using Table = data::FieldTable<Fields, data::NoTables>;

const Table<ExpeditionFields>& FileFields() {
    static const Table<ExpeditionFields> table = [] {
        const auto named = [](const std::string& id, const std::string& at, const data::NoTables&) {
            if (id.empty()) throw std::runtime_error(at + " is empty");
            return id;
        };
        const auto leg = Table<ExpeditionFile::Leg>()
                             .Reference("arena", &ExpeditionFile::Leg::arena, {"マップ", "Map"}, sim::ArenaFiles(), named)
                             .Help({"このステージで遊ぶマップ", "The map this stage is played on"})
                             // The first of the list takes no save's items and keeps none: rarely what a new stage is for.
                             .Reference("stage", &ExpeditionFile::Leg::stage, {"ルール", "Rules"}, StageList(), named, "field")
                             .Help({"safehouse：傷つかず、撃てない。raid：死ぬか時間切れで失敗。"
                                    "失敗すると、みんなで遊ぶときは持ち物を全部、一人のときはその回に拾った物を失う。"
                                    "field：死んでも復活し、持ち物は残る。"
                                    "training：持ち物を使わず、残さない",
                                    "safehouse: no harm, no shooting. raid: a death or the time running out fails it. "
                                    "A failure loses all that is carried when playing with others, what was picked up this time when alone. "
                                    "field: the dead come back with everything. training: nothing is brought in or kept"});
        const auto afterFailure =
            Table<AfterFailureFields>()
                .Case("leave", &AfterFailureFields::to, {"抜ける", "Leave"},
                      Table<ToLeave>()
                          .Mark("leave", {"抜ける", "Leave"})
                          .Help({"一人ならマップを選ぶ画面へ、みんなで遊ぶときはロビーへ戻ります", "Back to choosing a map when alone, to the lobby with others"}))
                .Case("leg", &AfterFailureFields::to, {"ステージへ戻る", "Back to a stage"},
                      Table<ToLeg>()
                          .Integer("leg", &ToLeg::leg, {"何番目のステージ", "Which stage"}, 1, {.min = 1.0, .max = data::kMostUnsigned32})
                          .Help({"上から数えた番号。ステージを消しても、この番号は変わりません", "Its number in the list. It stays as it is when a stage is removed"}));
        return Table<ExpeditionFields>()
            .Version(5)
            .Id("id", &ExpeditionFields::id, {"ID", "Id"}, sim::kMaxContentIdBytes)
            .Text("name", &ExpeditionFields::name, {"名前", "Name"}, {})
            .Help({"遊ぶ人がマップを選ぶときに見る名前", "What players see when they choose a map"})
            .List("legs", &ExpeditionFields::legs, {"ステージ", "Stages"}, data::GroupElement({"ステージ", "Stage"}, leg), {.min = 1})
            .Help({"上から順に遊びます。次へ進むには、マップに撤離地点か出発口が要ります。途中のステージが撤離地点だけだと、"
                   "みんなで遊んでチームのルールが「生存」のときは次へ進めません",
                   "Played from the top. To go on, a map needs an extraction point or a departure point. From a stage in the middle with only "
                   "an extraction point, players together on the survival rules do not go on"})
            .Choice("after_last", &ExpeditionFields::afterLast, {"最後のステージのあと", "After the last stage"},
                    {{"first", AfterLast::First, {"最初のステージへ戻る", "Back to the first stage"}}, {"leave", AfterLast::Leave, {"抜ける", "Leave"}}})
            .Help({"最後のステージから無事に出たあと。「抜ける」：一人ならマップを選ぶ画面へ、みんなで遊ぶときはロビーへ戻ります",
                   "Once the last stage is left alive. Leave: back to choosing a map when alone, to the lobby with others"})
            .Group("after_failure", &ExpeditionFields::afterFailure, {"失敗のあと", "After a failure"}, afterFailure)
            .Help({"死ぬか時間切れで終わったとき、または一人のときに途中でやめたとき。「抜ける」：一人ならマップを選ぶ画面へ、"
                   "みんなで遊ぶときはロビーへ戻ります",
                   "When a stage ends by death or by time, or a single player gives up on the way. Leave: back to choosing a map when "
                   "alone, to the lobby with others"});
    }();
    return table;
}

ExpeditionFile FileOf(ExpeditionFields read) {
    ExpeditionFile file{.id = std::move(read.id), .name = std::move(read.name), .legs = std::move(read.legs), .afterLast = read.afterLast, .afterFailure = {}};
    if (const auto* const to = std::get_if<ToLeg>(&read.afterFailure.to)) {
        if (to->leg > file.legs.size()) {
            throw data::FieldRefused("after_failure.leg",
                                     "after_failure.leg is " + std::to_string(to->leg) + ", of " + std::to_string(file.legs.size()) + " legs (counted from 1)",
                                     data::Words{"その番号のステージはありません", "There is no stage of this number"});
        }
        file.afterFailure = to->leg - 1;
    }
    return file;
}

std::optional<ExpeditionFile> ReadExpeditionFile(const std::string_view text, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        return FileOf(FileFields().Read(data::AsObject(document.Root(), "the expedition"), {}, "the expedition"));
    });
}

// The place of the one of this id; without one the member at is refused, in the words of missing.
template <typename Installed>
std::size_t PlaceOf(const std::vector<Installed>& installed, const std::string& id, const std::string& at, const std::string& what, data::Words missing) {
    const auto found = std::ranges::find(installed, id, &Installed::id);
    if (found == installed.end()) throw data::FieldRefused(at, at + ": no installed " + what + " has the id '" + id + "'", std::move(missing));
    return static_cast<std::size_t>(found - installed.begin());
}

std::optional<ExpeditionContent> Resolve(const ExpeditionFile& file, const std::vector<sim::ArenaContent>& arenas,
                                         const std::vector<StageContent>& stages, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        ExpeditionContent expedition{file.id, file.name, {}, file.afterLast, file.afterFailure};
        for (const ExpeditionFile::Leg& leg : file.legs) {
            const std::string at = "legs[" + std::to_string(expedition.legs.size()) + "].";
            const std::size_t arena = PlaceOf(arenas, leg.arena, at + "arena", "arena", {"そのマップはありません", "There is no such map"});
            const std::size_t stage = PlaceOf(stages, leg.stage, at + "stage", "stage", {"そのルールはありません", "There are no such rules"});
            expedition.legs.push_back({arena, stage});
        }
        return expedition;
    });
}

} // namespace

data::RecordNote ExpeditionRecord() {
    return {.files = ExpeditionList(),
            .added = data::RecordNote::New{.file = "expeditions/{id}.json", .type = "text", .id = "object_fps_pvp.expedition.{id}"},
            .id = "id",
            .title = "name",
            .fields = FileFields().Notes()};
}

std::optional<std::vector<std::string>> ParseExpeditionList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        return data::ParseFileList(text, "expeditions", "expedition", "an expedition file");
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<ExpeditionFile> ParseExpedition(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto file = ReadExpeditionFile(text, refusal);
    error = std::move(refusal.detail);
    return file;
}

std::optional<ExpeditionContent> ResolveExpedition(const ExpeditionFile& file, const std::vector<sim::ArenaContent>& arenas,
                                                   const std::vector<StageContent>& stages, std::string& error) {
    data::Refusal refusal;
    auto expedition = Resolve(file, arenas, stages, refusal);
    error = std::move(refusal.detail);
    return expedition;
}

std::optional<std::size_t> LegAfter(const ExpeditionContent& expedition, const std::size_t at) {
    if (at + 1 < expedition.legs.size()) return at + 1;
    if (expedition.afterLast == AfterLast::First) return std::size_t{0};
    return std::nullopt;
}

ExpeditionsRead ReadExpeditions(ContentReading& reading, const std::vector<sim::ArenaContent>& arenas, const std::vector<StageContent>& stages) {
    ExpeditionsRead read;
    std::vector<ExpeditionContent>& expeditions = read.expeditions;
    const auto files = reading.List(ExpeditionList(), ParseExpeditionList);
    for (const ContentReading::File& file : files.value_or(std::vector<ContentReading::File>{})) {
        if (!file.text) continue;  // said of the list
        data::Refusal refusal;
        const auto parsed = ReadExpeditionFile(*file.text, refusal);
        auto expedition = parsed ? Resolve(*parsed, arenas, stages, refusal) : std::nullopt;
        if (expedition && std::ranges::find(expeditions, expedition->id, &ExpeditionContent::id) != expeditions.end()) {
            refusal = {.member = "id",
                       .message = data::Words{"同じIDの遠征があります", "Another expedition has this id"},
                       .detail = "another installed expedition has the id '" + expedition->id + "'"};
            expedition.reset();
        }
        if (!expedition) {
            reading.Refuse(file.path, std::move(refusal));
            continue;
        }
        expeditions.push_back(std::move(*expedition));
        read.paths.push_back(file.path);
        reading.Read(file.path);
    }
    return read;
}

std::vector<ContentProblem> ExpeditionWarnings(const std::string& root, const std::vector<std::string>& paths, const GameContent& content) {
    std::vector<ContentProblem> warnings;
    const auto hasWayOut = [&](const std::size_t arena) {
        return std::ranges::any_of(content.scenes[arena].objects,
                                   [](const SceneObject& object) { return object.kind == kExtractsKind || object.kind == kDeployKind; });
    };
    // By a death or by the time. As a single player plays the stage: what the team's rules and the ends say is of neither.
    const auto fails = [&](const std::size_t stage) {
        const RuleTables rules = ComposeRules(content.rules, PlayEnd::Solo, content.rules.solo, stage);
        return rules.death.after == sim::AfterDeath::End || rules.timeLimit.seconds.has_value();
    };
    for (std::size_t e = 0; e < content.expeditions.size(); ++e) {
        const ExpeditionContent& expedition = content.expeditions[e];
        for (std::size_t i = 0; i < expedition.legs.size(); ++i) {
            const auto [arena, stage] = expedition.legs[i];
            const bool failing = fails(stage);
            if (hasWayOut(arena) || (!failing && !LegAfter(expedition, i))) continue;
            SceneProblem what{.member = "legs[" + std::to_string(i) + "].arena",
                              .message = failing ? Words{"このマップには撤離地点も出発口もありません。失敗でしか終われません",
                                                         "This map has no extraction point and no departure point: it can only end in failure"}
                                                 : Words{"このマップには撤離地点も出発口もありません。先へ進めません",
                                                         "This map has no extraction point and no departure point: nobody can go on"},
                              .detail = std::string("the map has neither an extraction point nor a departure point: ") +
                                        (failing ? "it can only end in failure" : "nobody can go on")};
            std::string said = root + "/" + paths[e] + ": " + what.detail;
            warnings.push_back({.path = paths[e], .what = std::move(what), .error = std::move(said)});
        }
    }
    return warnings;
}

} // namespace object_fps_pvp::world
