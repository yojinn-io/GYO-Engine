// What a game says it has: the contract's examples (tests/editor/contract, which the game's tests read too), the checks
// of values the description asks for, a new thing's values, and the text in both languages.
#include "editor/foundation/Description.hpp"
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Play.hpp"
#include "editor/foundation/Values.hpp"

#include "TestSupport.hpp"

#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <set>

using namespace editor;
using namespace editor_tests;
namespace Json = GYO::Engine::Json;

namespace {

const ListIds kLists{{"loot_tables", {"crate_common", "rifle_kit"}}, {"merchants", {"outfitter"}}, {"timelines", {"leave"}}};

Description Example(const std::string& name = "description.json") {
    return Need(ParseDescription(ReadFile(kContract / name)));
}

// "member word value" of each problem of a kind's data; every word is one the editor has.
std::vector<std::string> Wrong(const Kind& kind, const std::string& data, const ListIds& lists = kLists) {
    const auto document = Need(Json::Parse(data));
    std::vector<std::string> wrong;
    for (const Problem& problem : CheckValues(kind.fields, *document.Root().AsObject(), lists)) {
        const Phrase& phrase = std::get<Phrase>(problem.message);
        CHECK(Words::Foundation().Has(phrase.word));
        wrong.push_back(problem.member + " " + phrase.word);
        for (const auto& value : phrase.values) wrong.back() += " " + value.second;
    }
    return wrong;
}

// The places a sentence has for values.
std::multiset<std::string> Places(const std::string_view text) {
    std::multiset<std::string> places;
    for (std::size_t at = text.find('{'); at != std::string_view::npos; at = text.find('{', at + 1)) {
        places.emplace(text.substr(at, text.find('}', at) - at));
    }
    return places;
}

// The data with one member's value replaced (or added), or without it.
std::string With(const std::string& data, const std::string_view member, const std::optional<std::string>& value) {
    const auto document = Need(Json::Parse(data));
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    for (const Json::Member one : *document.Root().AsObject()) {
        if (one.key == member) continue;
        writer.Key(one.key);
        Json::WriteValue(writer, one.value);
    }
    if (value) {
        writer.Key(member);
        Json::WriteValue(writer, Need(Json::Parse(*value)).Root());
    }
    writer.EndObject();
    REQUIRE(writer.Finish());
    return text;
}

} // namespace

TEST_CASE("the contract's examples read, or do not, as its list says") {
    const auto document = Need(Json::Parse(ReadFile(kContract / "cases.json")));
    int read = 0;
    for (const Json::Value value : *document.Root().AsObject()->Find("cases")->AsArray()) {
        const Json::ObjectView one = *value.AsObject();
        const std::string file(*one.Find("file")->AsString());
        const std::string_view format = *one.Find("format")->AsString();
        const std::string text = ReadFile(kContract / file);
        CAPTURE(file);
        if (format == "gyo.game_description") {
            CHECK(ParseDescription(text).has_value() == *one.Find("reads")->AsBool());
        } else if (format == "gyo.check_answer") {
            CHECK(ParseCheckAnswer(text).has_value() == *one.Find("reads")->AsBool());
        } else if (format == "gyo.play_answer") {
            CHECK(ParsePlayAnswer(text).has_value() == *one.Find("reads")->AsBool());
        } else {
            CHECK((format == "gyo.check_request" || format == "gyo.play_request"));
            continue; // the game reads it
        }
        ++read;
    }
    CHECK(read > 0);
}

TEST_CASE("a member of the wrong kind or outside what the contract allows is refused, not dropped") {
    const std::string good = ReadFile(kContract / "description.json");
    const auto reads = [&](const std::string& written, const std::string& instead) {
        std::string text = good;
        REQUIRE(text.find(written) != std::string::npos);
        return ParseDescription(text.replace(text.find(written), written.size(), instead)).has_value();
    };
    CHECK(reads("\"min\": 0", "\"min\": 1"));
    CHECK_FALSE(reads("\"min\": 0", "\"min\": \"0\""));
    CHECK_FALSE(reads("\"optional\": true", "\"optional\": \"true\""));
    CHECK_FALSE(reads("\"first_id\": 1,", "\"first_id\": 0,"));
    CHECK_FALSE(reads("\"first_id\": 1,", "\"first_id\": 100000,"));
    CHECK_FALSE(reads("\"pivot\": [0, 0, 0.5]", "\"pivot\": [5, 0, 0.5]"));
    CHECK_FALSE(reads("\"size\": [0.4, 0.2, 0.4]", "\"size\": [0.4, 0, 0.4]"));
    CHECK_FALSE(reads("\"color\": [0.9, 0.8, 0.3]", "\"color\": [9, 0.8, 0.3]"));
    CHECK_FALSE(reads("maps/arenas.json", "../maps/arenas.json"));
    CHECK_FALSE(reads("\"object_fps_pvp\"", "\"../object_fps_pvp\""));
    CHECK_FALSE(reads("\"catalog_type\"", "\"index\": \"a.json\", \"member\": \"a\", \"catalog_type\""));
}

TEST_CASE("a description's kinds, fields and lists are there to use") {
    const Description description = Example();
    CHECK(description.untranslated.empty());
    const Kind* chests = description.FindKind("chests");
    REQUIRE(chests != nullptr);
    CHECK(chests->firstId == 801);
    CHECK(chests->againstWall);
    CHECK(chests->icon == "chest");
    CHECK(description.FindKind("pickups")->icon.empty());
    CHECK(std::get<std::string>(chests->box.size) == "size");
    const Field* slots = chests->FindField("slots");
    REQUIRE(slots != nullptr);
    CHECK(slots->type == FieldType::Integer);
    CHECK(slots->max == 24.0);
    CHECK(slots->label == LocalText{"枠の数", "Slots"});
    CHECK(std::get<std::array<std::string, 3>>(description.FindKind("doors")->box.size)[2] == "thickness");
    CHECK(description.lists.size() == 3);
}

TEST_CASE("a type this editor does not know is shown as written, a text in one language is shown and said") {
    const Description newer = Example("description_newer.json");
    CHECK(newer.kinds.front().FindField("lock")->type == FieldType::Raw);
    const Description one = Example("description_one_language.json");
    CHECK(one.untranslated == std::vector<std::string>{"chests.slots.label.en"});
    CHECK(one.kinds.front().FindField("slots")->label.In(Language::English) == "枠");
}

TEST_CASE("a new thing has the values the description starts it with, and they pass its own check") {
    const Description description = Example();
    for (const Kind& kind : description.kinds) {
        CAPTURE(kind.kind);
        const auto values = NewValues(kind, {.at = {1.5, 2, -3}}, kLists);
        if (kind.kind == "pickups") { // its content is raw: only the game knows one
            REQUIRE_FALSE(values.has_value());
            CHECK(values.error().code == ErrorCode::CannotPlace);
            CHECK(values.error().detail == "pickups.content");
            CHECK(std::get<Phrase>(WhyNoNew(kind, kLists)->message).word == "place.copy");
            continue;
        }
        CHECK(Wrong(kind, Need(values)).empty());
    }
    CHECK(Need(NewValues(*description.FindKind("chests"), {.at = {1.5, 2, -3}, .yaw = 0.5}, kLists)) ==
          R"({"at":[1.5,2.0,-3.0],"yaw":0.5,"size":[1.0,0.6,0.6],"color":[0.45,0.32,0.18],"slots":12,"table":"crate_common"})");
    CHECK_FALSE(WhyNoNew(*description.FindKind("chests"), kLists).has_value());
    CHECK(std::get<Phrase>(WhyNoNew(*description.FindKind("chests"), {})->message) == Phrase{"place.list", {{"list", "loot_tables"}}});
}

TEST_CASE("an empty field is filled with a value of its own type and range, or not at all") {
    const auto field = [](const FieldType type) {
        Field one;
        one.name = "one";
        one.type = type;
        return one;
    };
    Field number = field(FieldType::Number);
    CHECK(StartValue(number, {}) == "0");
    number.above = 4;
    CHECK(StartValue(number, {}) == "5");
    number.above.reset();
    number.nonzero = true;
    CHECK(StartValue(number, {}) == "1");
    number.min = 3;
    CHECK(StartValue(number, {}) == "3");
    number.min.reset();
    number.max = -2;
    CHECK(StartValue(number, {}) == "-2");
    number.initial = "7.5";
    CHECK(StartValue(number, {}) == "7.5");
    Field table = field(FieldType::Reference);
    table.list = "loot_tables";
    CHECK_FALSE(StartValue(table, {}).has_value());
    CHECK_FALSE(StartValue(table, {{"loot_tables", {}}}).has_value());
    CHECK(StartValue(table, {{"loot_tables", {"crate", "rare"}}}) == "\"crate\"");
    CHECK_FALSE(StartValue(field(FieldType::Raw), {}).has_value());
    // In a group, what need not be there is left out.
    Field group = field(FieldType::Group);
    Field empty = field(FieldType::Text);
    empty.name = "two";
    empty.optional = true;
    group.fields = {field(FieldType::Boolean), empty};
    CHECK(StartValue(group, {}) == R"({"one":false})");
}

TEST_CASE("a description written wrongly is refused where it is wrong") {
    const std::string good = ReadFile(kContract / "description.json");
    // The example with the first of a text written in another way.
    const auto written = [&](const std::string_view text, const std::string_view instead) {
        const std::size_t at = good.find(text);
        REQUIRE(at != std::string::npos);
        return std::string(good).replace(at, text.size(), instead);
    };
    const auto refusedAt = [](const std::string& text) {
        const auto read = ParseDescription(text);
        return read ? "read" : read.error().detail;
    };
    CHECK(refusedAt(good) == "read");
    CHECK(refusedAt(With(good, "product", "\"a/b\"")) == "product");
    CHECK(refusedAt(With(good, "player", "5")) == "player");
    CHECK(refusedAt(With(good, "placeable", "5")) == "placeable");
    CHECK(refusedAt(written("\"first_id\": 1,", "\"first_id\": \"1\",")) == "doors.first_id");
    CHECK(refusedAt(written(R"("size": ["width", "height", "thickness"], )", "")) == "doors.box");
    CHECK(refusedAt(written(R"(, "color": "color"},)", "},")) == "doors.box");
    CHECK(refusedAt(written(R"("height", "thickness"])", R"("height"])")) == "doors.box.size");
    CHECK(refusedAt(written(R"("label": {"ja": "ドロップ表", "en": "Loot tables"}, )", "")) == "lists.loot_tables.label");
    CHECK(refusedAt(written(R"(, "label": {"ja": "撃たれたとき", "en": "When shot"})", "")) == "targets.overhead.engaged.label");
    // Away from a wall when it does not say.
    const Description quiet = Need(ParseDescription(written("\"against_wall\": false,", "")));
    CHECK_FALSE(quiet.FindKind("doors")->againstWall);
}

TEST_CASE("a number or an angle can say how far its buttons change it; an angle's step divides a turn") {
    const auto read = [](const std::string& field) {
        std::string text = ReadFile(kContract / "description.json");
        const std::string step = R"("step": 0.2617994, )";
        const std::string yaw = R"({"name": "yaw", "type": "angle", "label": {"ja": "向き", "en": "Direction"}, )" + step + R"("initial": 0})";
        text.replace(text.find(yaw), yaw.size(), yaw + R"(, {"name": "more", "label": {"ja": "j", "en": "e"}, )" + field + "}");
        return ParseDescription(text);
    };
    const auto stepOf = [&](const std::string& field) {
        const Description description = Need(read(field));
        const auto& fields = description.FindKind("doors")->fields;
        return std::ranges::find(fields, "more", &Field::name)->step;
    };
    CHECK(std::ranges::find(Example().FindKind("doors")->fields, "yaw", &Field::name)->step == 0.2617994);
    CHECK_FALSE(stepOf(R"("type": "angle")").has_value());
    CHECK(stepOf(R"("type": "angle", "step": 1.5707963)") == 1.5707963);
    CHECK(stepOf(R"("type": "angle", "step": 0.0087266)") == 0.0087266); // half a degree
    CHECK(stepOf(R"("type": "angle", "step": 6.2831853)") == 6.2831853); // the whole of it
    CHECK(stepOf(R"("type": "number", "step": 0.3)") == 0.3);
    CHECK_FALSE(stepOf(R"("type": "text", "step": "a walk")").has_value()); // no member of a text
    for (const char* wrong : {R"("type": "number", "step": 0)", R"("type": "number", "step": -1)", R"("type": "number", "step": "far")", R"("type": "angle", "step": 1)", R"("type": "angle", "step": 0.26)",
                              R"("type": "angle", "step": 20)"}) {
        CAPTURE(wrong);
        CHECK_FALSE(read(wrong).has_value());
    }
}

TEST_CASE("what a new map is made of reads, or is refused where it is wrong") {
    const std::string good = R"({"files": [{"path": "maps/{id}.json", "register": {"type": "text", "id": "game.arena.{id}"},
        "index": {"file": "maps/arenas.json", "member": "arenas"}, "content": {"id": "{id}", "wide": "{width}"}}],
        "terrain": {"map": "game.map.{id}", "region": "game.map.{id}.{file}", "folder": "maps/{id}", "source": "maps-src/{id}", "cell": 0.5}})";
    const auto read = [&](const std::string_view text, const std::string_view instead) {
        std::string made = good;
        REQUIRE(made.find(text) != std::string::npos);
        return ParseDescription(With(ReadFile(kContract / "description.json"), "new_map", made.replace(made.find(text), text.size(), instead)));
    };
    CHECK_FALSE(Example().newMap.has_value());
    const NewMap map = Need(read("", "")).newMap.value();
    REQUIRE(map.files.size() == 1);
    CHECK(map.files[0].path == "maps/{id}.json");
    CHECK(map.files[0].registerId == "game.arena.{id}");
    CHECK(map.files[0].index == "maps/arenas.json");
    CHECK(map.files[0].member == "arenas");
    const auto content = Need(Json::Parse(map.files[0].content));
    CHECK(*content.Root().AsObject()->Find("wide")->AsString() == "{width}");
    CHECK(map.terrain.region == "game.map.{id}.{file}");
    CHECK(map.terrain.source == "maps-src/{id}");
    CHECK(map.terrain.cell == 0.5);

    const auto refusedAt = [&](const std::string_view text, const std::string_view instead) {
        const auto wrong = read(text, instead);
        return wrong ? "read" : wrong.error().detail;
    };
    CHECK(refusedAt("maps/{id}.json", "maps/new.json") == "new_map.files[0].path");
    CHECK(refusedAt("game.arena.{id}", "game.arena") == "new_map.files[0].register.id");
    CHECK(refusedAt("maps/arenas.json", "lists/arenas.json") == "new_map.files[0].path");
    CHECK(refusedAt(R"({"id": "{id}", "wide": "{width}"})", "5") == "new_map.files[0].content");
    CHECK(refusedAt(".{file}", "") == "new_map.terrain.region");
    CHECK(refusedAt("maps-src/{id}", "../{id}") == "new_map.terrain.source");
    CHECK(refusedAt("0.5", "0") == "new_map.terrain.cell");
}

#ifdef GYO_EDITOR_GAME_DESCRIPTION
// The description in the repository (games/<product>/editor/description.json), written by the game's program.
TEST_CASE("the game's own description reads, and each kind it can start a new one of passes its own check") {
    const Description description = Need(ParseDescription(ReadFile(GYO_EDITOR_GAME_DESCRIPTION)));
    CHECK(description.untranslated.empty());
    CHECK(description.newMap.has_value());
    ListIds lists;
    for (const ListSource& list : description.lists) lists[list.name] = {"first"};
    for (const RecordKind& record : description.records) lists[record.name] = lists[ListKey(record.name, true)] = {"first"};
    for (const Kind& kind : description.kinds) {
        CAPTURE(kind.kind);
        if (const auto why = WhyNoNew(kind, lists)) {
            CHECK(std::get<Phrase>(why->message).word == "place.copy"); // a raw one with nothing to start with
            continue;
        }
        CHECK(Wrong(kind, Need(NewValues(kind, {}, lists)), lists).empty());
    }
}

// As the big one's left arm strikes the ground: what it does with the arm is long to write, and as good for a straight one.
TEST_CASE("the game's own description: slam_left made straight from round keeps its moves and its height") {
    const Description description = Need(ParseDescription(ReadFile(GYO_EDITOR_GAME_DESCRIPTION)));
    const RecordKind* characters = description.FindRecord("characters");
    REQUIRE(characters != nullptr);
    const auto attacks = std::ranges::find(characters->fields, "attacks", &Field::name);
    REQUIRE((attacks != characters->fields.end() && !attacks->fields.empty()));
    const Field& attack = attacks->fields.front();
    const auto straight = std::ranges::find(attack.cases, "width_metres", &Case::by);
    REQUIRE(straight != attack.cases.end());
    const std::string moves = R"([{"part":"left","landing":1,"offset":[0,1,0],"above_metres":3.5,"drop_seconds":0.2,"return_seconds":0.8}])";
    const auto round = Need(Json::Parse(R"({"name":"slam_left","aim":"target","damage":30,"reach_metres":14,"radius_metres":2,"height_metres":2.5,)"
                                        R"("windup_seconds":1.4,"recovery_seconds":3.8,"cooldown_seconds":10.4,"moves":)" + moves + "}"));
    const auto text = AsCase(attack, round.Root(), *straight, {});
    REQUIRE(text);
    const auto made = Need(Json::Parse(*text));
    const Json::ObjectView now = *made.Root().AsObject();
    CHECK_FALSE(now.Find("radius_metres"));
    CHECK(now.Find("width_metres"));
    REQUIRE((now.Find("moves") && now.Find("height_metres")));
    const auto written = [](const Json::Value& value) {
        std::string json;
        Json::Writer writer(json);
        Json::WriteValue(writer, value);
        REQUIRE(writer.Finish());
        return json;
    };
    CHECK(written(*now.Find("moves")) == written(*round.Root().AsObject()->Find("moves")));
    CHECK(*now.Find("height_metres")->AsDouble() == 2.5);
}
#endif

TEST_CASE("a value is checked by its field: there, its type, its range, its list") {
    const Description description = Example();
    const Kind& chest = *description.FindKind("chests");
    const std::string good = Need(NewValues(chest, {}, kLists));
    using Said = std::vector<std::string>;
    CHECK(Wrong(chest, With(good, "slots", {})) == Said{"slots check.missing"});
    CHECK(Wrong(chest, With(good, "slots", "99")) == Said{"slots check.max 24"});
    CHECK(Wrong(chest, With(good, "slots", "24")).empty());
    CHECK(Wrong(chest, With(good, "slots", "1")).empty());
    CHECK(Wrong(chest, With(good, "slots", "0")) == Said{"slots check.min 1"});
    CHECK(Wrong(chest, With(good, "slots", "12.0")) == Said{"slots check.whole"});
    CHECK(Wrong(chest, With(good, "slots", "\"12\"")) == Said{"slots check.type"});
    CHECK(Wrong(chest, With(good, "reach", "0")) == Said{"reach check.above 0"});
    CHECK(Wrong(chest, With(good, "size", "[1, 0, 1]")) == Said{"size check.above 0"});
    CHECK(Wrong(chest, With(good, "color", "[0, 1, 1.5]")) == Said{"color check.max 1"});
    CHECK(Wrong(chest, With(good, "at", "[1, 2]")) == Said{"at check.type"});
    CHECK(Wrong(chest, With(good, "table", "\"gone\"")) == Said{"table check.reference gone"});
    // A list that could not be read says nothing about its references.
    CHECK(Wrong(chest, good, {}).empty());
    // What the description does not have is not the editor's to judge.
    CHECK(Wrong(chest, With(good, "newer", "1")).empty());

    const Kind& door = *description.FindKind("doors");
    const std::string shut = Need(NewValues(door, {}, kLists));
    CHECK(Wrong(door, With(shut, "swing", "0")) == Said{"swing check.nonzero"});
    // The author sees degrees.
    CHECK(Wrong(door, With(shut, "swing", "3.5")) == Said{"swing check.max 180°"});
    const Kind& target = *description.FindKind("targets");
    const std::string standing = Need(NewValues(target, {}, kLists));
    CHECK(Wrong(target, With(standing, "overhead", "\"never\"")) == Said{"overhead check.choice"});
    CHECK(Wrong(target, With(standing, "name", "\"" + std::string(65, 'a') + "\"")) == Said{"name check.long"});
    CHECK(Wrong(target, With(standing, "name", "\"" + std::string(64, 'a') + "\"")).empty());

    Field id;
    id.name = "key";
    id.type = FieldType::Id;
    id.minBytes = 2;
    id.maxBytes = 3;
    const auto word = [&](const std::string& value) {
        const Problems wrong = CheckValue(id, Need(Json::Parse(value)).Root(), {});
        return wrong.empty() ? "" : std::get<Phrase>(wrong.front().message).word;
    };
    CHECK(word("\"a_1\"") == "");
    CHECK(word("\"ab\"") == "");
    CHECK(word("\"a\"") == "check.short");
    CHECK(word("\"a.b\"") == "check.id");

    const Kind& pickup = *description.FindKind("pickups");
    CHECK(Wrong(pickup, R"({"at":[0,0,0],"yaw":0,"content":{"item":"x"},"respawn":{"seconds":0}})") ==
          Said{"respawn.seconds check.above 0"});
}

TEST_CASE("the editor's own text has both languages, and one without is refused by name") {
    const std::string own = ReadFile(GYO_EDITOR_WORDS);
    (void)Need(Words::Parse(own)); // names the word when one is wrong
    const auto document = Need(Json::Parse(own));
    for (const Json::Value value : *document.Root().AsObject()->Find("words")->AsArray()) {
        CAPTURE(*value.AsObject()->Find("word")->AsString());
        CHECK(Places(*value.AsObject()->Find("ja")->AsString()) == Places(*value.AsObject()->Find("en")->AsString()));
    }
    const Words& words = Words::Foundation();
    CHECK(words.Text("check.missing", Language::Japanese) == "未入力です");
    CHECK(words.Text(Phrase{"check.max", {{"max", "24"}}}, Language::Japanese) == "24 以下にしてください");
    CHECK(words.Text("no.such.word", Language::English) == "no.such.word");
    // A value that looks like a place is not filled again.
    const Words two = Need(Words::Parse(R"({"schema": "gyo.editor_words", "version": 1, "words": [{"word": "two", "ja": "{a}{b}", "en": "{a}{b}"}]})"));
    CHECK(two.Text(Phrase{"two", {{"a", "{b}"}, {"b", "{a}"}}}, Language::English) == "{b}{a}");

    const auto file = [](const std::string& entries) {
        return Words::Parse(R"({"schema": "gyo.editor_words", "version": 1, "words": [)" + entries + "]}");
    };
    const auto noEnglish = file(R"({"word": "a.b", "ja": "あ"})");
    REQUIRE_FALSE(noEnglish.has_value());
    CHECK(noEnglish.error().detail == "a.b");
    CHECK(noEnglish.error().message == "a word has no en");
    CHECK_FALSE(file(R"({"word": "a", "ja": "あ", "en": "a"}, {"word": "a", "ja": "い", "en": "i"})").has_value());
    CHECK_FALSE(words.With(Need(file(R"({"word": "check.missing", "ja": "あ", "en": "a"})"))).has_value());
    CHECK(Need(words.With(Need(file(R"({"word": "level.a", "ja": "あ", "en": "a"})")))).Has("level.a"));
}
