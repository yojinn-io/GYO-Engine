#include "object_fps_pvp/sim/EffectDefinition.hpp"

#include "object_fps_pvp/sim/Arena.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "sim/Records.hpp"

#include <stdexcept>
#include <utility>

namespace object_fps_pvp::sim {

namespace {

template <typename Fields>
using Table = data::FieldTable<Fields, data::NoTables>;

const Table<EffectDefinition>& EffectTable() {
    static const Table<EffectDefinition> table = [] {
        const auto beat =
            Table<EffectBeat>()
                .Number("seconds", &EffectBeat::seconds, {"間隔", "Interval"},
                        {.range = {.max = kMostEffectSeconds, .above = 0.0}, .initial = 2.0, .unit = "s", .refusal = "is not above 0 and at most a day"})
                .Help({"この時間ごとに 1 回、体力が変わります", "The HP changes once each time this has gone by"})
                .Integer("hp", &EffectBeat::hp, {"体力の増減", "HP"}, -1,
                         {.min = static_cast<double>(-kMostEffectPoints), .max = static_cast<double>(kMostEffectPoints), .nonzero = true},
                         "is 0 or beyond " + std::to_string(kMostEffectPoints) + " points")
                .Help({"1 回で変わる体力。プラスで回復、マイナスで減ります", "How much HP changes each time: above 0 it heals, below 0 it takes"})
                .Integer("stops_at", &EffectBeat::stopsAt, {"ここで止まる", "Stops at"}, 1,
                         {.min = 0.0, .max = static_cast<double>(kMostEffectPoints)})
                .Help({"体力を減らすとき、残りがこの数になったら、それより減らしません。未入力なら、倒れるまで減ります", "For an effect that takes HP: it stops once this much is left. If empty, it goes on until they die"})
                .Rule("stops_at", {"体力を減らすときだけ書けます", "Only for one that takes HP"}, [](const EffectBeat& read, const data::NoTables&) {
                    return read.stopsAt && read.hp > 0 ? std::optional<std::string>("stops_at with hp above 0: it takes nothing") : std::nullopt;
                });
        const auto changes = Table<EffectChanges>().Integer(
            "movement_speed", &EffectChanges::movementSpeed, {"歩く速さ（千分率）", "Walking speed (thousandths)"}, 200,
            {.min = static_cast<double>(-kMostEffectChange), .max = static_cast<double>(kMostEffectChange)})
            .Help({"ふだんの速さからの増減。200 で 2 割速く、-300 で 3 割遅くなります。-1000 で動けません", "Added to the usual speed: 200 is a fifth faster, -300 three tenths slower, -1000 stands still"});
        return Table<EffectDefinition>()
            .Version(1)
            .Id("id", &EffectDefinition::id, {"ID", "Id"}, kMaxContentIdBytes)
            .Line("name", &EffectDefinition::name, {"名前", "Name"}, {.line = "effect.{id}.name", .maxBytes = kMaxItemNameBytes, .lineMaxBytes = kMaxLineBytes})
            .Help({"効果の名前。遊ぶ人に見せる言葉で書きます", "The name of the effect, in words for players"})
            .Boolean("good", &EffectDefinition::good, {"良い効果", "Good for who has it"}, false)
            .Help({"付いた人に良い効果なら入れ、悪い効果なら切ります", "On when it is good for whoever has it, off when it is bad"})
            .Group("every", &EffectDefinition::every, {"くり返し", "Time and again"}, beat)
            .Help({"付いている間、決まった時間ごとに体力を変えます", "Changes the HP time and again while it lasts"})
            .Group("changes", &EffectDefinition::changes, {"数値の変化", "Changes"}, changes)
            .Help({"付いている間だけ変わる数値", "What is different while it lasts"})
            .Rule("every", {"「くり返し」か「数値の変化」が必要です", "It does nothing: neither time and again nor a change"},
                  [](const EffectDefinition& read, const data::NoTables&) {
                      return !read.every && !read.changes ? std::optional<std::string>("neither every nor changes: it does nothing") : std::nullopt;
                  });
    }();
    return table;
}

} // namespace

data::ContentList EffectFiles() { return {"effects", {"効果", "Effects"}, data::ListedFiles{"effects/effects.json", "effects"}}; }

data::RecordNote EffectRecord() {
    return {.files = EffectFiles(),
            .added = data::RecordNote::New{.file = "effects/{id}.json", .type = "text", .id = "object_fps_pvp.effect.{id}"},
            .id = "id",
            .title = "name",
            .fields = EffectTable().Notes()};
}

std::optional<std::vector<std::string>> ParseEffectList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        return data::ParseFileList(text, "effects", "effect", "an effect file", data::EmptyList::Taken);
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<EffectDefinition> ParseEffect(const std::string_view text, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        return EffectTable().Read(data::AsObject(document.Root(), "the effect"), {}, "the effect");
    });
}

std::optional<EffectDefinition> ParseEffect(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto effect = ParseEffect(text, refusal);
    error = std::move(refusal.detail);
    return effect;
}

} // namespace object_fps_pvp::sim
