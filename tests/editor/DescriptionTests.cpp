// What a game says it has: the contract's examples (tests/editor/contract, which the game's tests read too), the checks
// of values the description asks for, a new thing's values, and the text in both languages.
#include "editor/foundation/Description.hpp"
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Values.hpp"

#include "TestSupport.hpp"

#include "engine/json/Document.hpp"

#include <algorithm>

using namespace editor;
using namespace editor_tests;
namespace Json = GYO::Engine::Json;

namespace {

const ListIds kLists{{"loot_tables", {"crate_common", "rifle_kit"}}, {"merchants", {"outfitter"}}, {"timelines", {"leave"}}};

Description Example(const std::string& name = "description.json") {
    return Need(ParseDescription(ReadFile(kContract / name)));
}

// "member: message" of each problem of a kind's data, in English.
std::vector<std::string> Wrong(const Kind& kind, const std::string& data) {
    const auto document = Need(Json::Parse(data));
    std::vector<std::string> wrong;
    for (const Problem& problem : CheckValues(kind.fields, *document.Root().AsObject(), kLists)) {
        wrong.push_back(problem.member + ": " + problem.Message(Words::Foundation(), Language::English));
    }
    return wrong;
}

// The data with one member's value replaced, or without it when value is empty.
std::string With(const std::string& data, const std::string_view member, const std::string_view value) {
    const auto document = Need(Json::Parse(data));
    std::string text = "{";
    for (const Json::Member one : *document.Root().AsObject()) {
        if (one.key == member) continue;
        const auto start = data.find("\"" + std::string(one.key) + "\":");
        const auto next = data.find(",\"", start);
        text += data.substr(start, (next == std::string::npos ? data.size() - 1 : next) - start) + ",";
    }
    if (!value.empty()) return text + "\"" + std::string(member) + "\":" + std::string(value) + "}";
    text.back() = '}';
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
        } else {
            continue; // the game reads it
        }
        ++read;
    }
    CHECK(read > 0);
}

TEST_CASE("a description's kinds, fields and lists are there to use") {
    const Description description = Example();
    CHECK(description.untranslated.empty());
    const Kind* chests = description.FindKind("chests");
    REQUIRE(chests != nullptr);
    CHECK(chests->firstId == 801);
    CHECK(chests->againstWall);
    CHECK(std::get<std::string>(chests->box.size) == "size");
    const Field* slots = chests->FindField("slots");
    REQUIRE(slots != nullptr);
    CHECK(slots->type == FieldType::Integer);
    CHECK(slots->max == 24.0);
    CHECK(slots->label == LocalText{"枠", "Slots"});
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
        const auto values = NewValues(kind, {1.5, 2, -3}, kLists);
        if (kind.kind == "pickups") { // its content is raw: only the game knows one
            REQUIRE_FALSE(values.has_value());
            CHECK(values.error().code == ErrorCode::CannotPlace);
            CHECK(values.error().detail == "pickups.content");
            continue;
        }
        CHECK(Wrong(kind, Need(values)).empty());
    }
    CHECK(Need(NewValues(*description.FindKind("chests"), {1.5, 2, -3}, kLists)) ==
          R"({"at":[1.5,2.0,-3.0],"yaw":0,"size":[1.0,0.6,0.6],"color":[0.45,0.32,0.18],"slots":12,"table":"crate_common"})");
    CHECK_FALSE(NewValues(*description.FindKind("chests"), {}, {}).has_value());
}

#ifdef GYO_EDITOR_GAME_DESCRIPTION
// The description in the repository (games/<product>/editor/description.json), written by the game's program.
TEST_CASE("the game's own description reads, and each kind it can start a new one of passes its own check") {
    const Description description = Need(ParseDescription(ReadFile(GYO_EDITOR_GAME_DESCRIPTION)));
    CHECK(description.untranslated.empty());
    ListIds lists;
    for (const ListSource& list : description.lists) lists[list.name] = {"first"};
    for (const Kind& kind : description.kinds) {
        CAPTURE(kind.kind);
        const auto values = NewValues(kind, {}, lists);
        if (!values && values.error().code == ErrorCode::CannotPlace) {
            const std::string member = values.error().detail.substr(kind.kind.size() + 1);
            const Field* field = kind.FindField(member);
            REQUIRE(field != nullptr);
            CHECK(field->type == FieldType::Raw);
            continue;
        }
        const auto document = Need(Json::Parse(Need(values)));
        CHECK(CheckValues(kind.fields, *document.Root().AsObject(), lists).empty());
    }
}
#endif

TEST_CASE("a value is checked by its field: there, its type, its range, its list") {
    const Description description = Example();
    const Kind& chest = *description.FindKind("chests");
    const std::string good = Need(NewValues(chest, {}, kLists));
    using Said = std::vector<std::string>;
    CHECK(Wrong(chest, With(good, "slots", "")) == Said{"slots: Not filled in"});
    CHECK(Wrong(chest, With(good, "slots", "99")) == Said{"slots: Must be 24 or less"});
    CHECK(Wrong(chest, With(good, "slots", "24")).empty());
    CHECK(Wrong(chest, With(good, "slots", "0")) == Said{"slots: Must be 1 or more"});
    CHECK(Wrong(chest, With(good, "slots", "12.0")) == Said{"slots: Must be a whole number"});
    CHECK(Wrong(chest, With(good, "slots", "\"12\"")) == Said{"slots: Not a value this takes"});
    CHECK(Wrong(chest, With(good, "reach", "0")) == Said{"reach: Must be more than 0"});
    CHECK(Wrong(chest, With(good, "size", "[1, 0, 1]")) == Said{"size: Must be more than 0"});
    CHECK(Wrong(chest, With(good, "color", "[0, 1, 1.5]")) == Said{"color: Must be 1 or less"});
    CHECK(Wrong(chest, With(good, "at", "[1, 2]")) == Said{"at: Not a value this takes"});
    CHECK(Wrong(chest, With(good, "table", "\"gone\"")) == Said{"table: There is no \"gone\""});
    // What the description does not have is not the editor's to judge.
    CHECK(Wrong(chest, With(good, "newer", "1")).empty());

    const Kind& door = *description.FindKind("doors");
    CHECK(Wrong(door, With(Need(NewValues(door, {}, kLists)), "swing", "0")) == Said{"swing: Cannot be 0"});
    const Kind& target = *description.FindKind("targets");
    const std::string standing = Need(NewValues(target, {}, kLists));
    CHECK(Wrong(target, With(standing, "overhead", "\"never\"")) == Said{"overhead: Not one of the choices"});
    CHECK(Wrong(target, With(standing, "name", "\"" + std::string(65, 'a') + "\"")) == Said{"name: Too long"});
    const Kind& pickup = *description.FindKind("pickups");
    CHECK(Wrong(pickup, R"({"at":[0,0,0],"yaw":0,"content":{"item":"x"},"respawn":{"seconds":0}})") ==
          Said{"respawn.seconds: Must be more than 0"});
}

TEST_CASE("the editor's own text has both languages, and one without is refused by name") {
    const Words& words = Words::Foundation();
    CHECK(words.Text("check.missing", Language::Japanese) == "まだ入っていません");
    CHECK(words.Text(Phrase{"check.max", {{"max", "24"}}}, Language::Japanese) == "24 以下にしてください");
    CHECK(words.Text("no.such.word", Language::English) == "no.such.word");
    // A value that looks like a place is not filled again.
    CHECK(words.Text(Phrase{"check.reference", {{"id", "{id}"}}}, Language::English) == "There is no \"{id}\"");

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
