// The game's data other than its maps, as its description says it: the contract's examples (contract/data, which the
// game's tests read too), and what the fields that are not one plain value are checked by and start with.
#include "TestSupport.hpp"

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Values.hpp"

#include "engine/json/Document.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace editor;
using namespace editor_tests;
namespace Json = GYO::Engine::Json;

namespace {

const std::filesystem::path kData = kContract / "data";
using Said = std::vector<std::string>;

std::string Text(const Json::ObjectView& object, const std::string_view key) { return std::string(*object.Find(key)->AsString()); }

// The text with what is written once in it written another way.
std::string Instead(std::string text, const std::string& written, const std::string& instead) {
    const std::size_t at = text.find(written);
    REQUIRE(at != std::string::npos);
    REQUIRE(text.find(written, at + 1) == std::string::npos);
    return text.replace(at, written.size(), instead);
}

Description Example() { return Need(ParseDescription(ReadFile(kData / "description.json"))); }

Description Written(const std::string& written, const std::string& instead) {
    return Need(ParseDescription(Instead(ReadFile(kData / "description.json"), written, instead)));
}

// The example's content: every record there is, and what refers to it.
struct Content final {
    explicit Content(const Description& description, const std::string& changed = "", const std::string& instead = "") {
        for (const RecordKind& kind : description.records) {
            const auto folder = std::filesystem::path(kind.index).parent_path();
            const auto index = Need(Json::Parse(ReadFile(kData / "content" / kind.index)));
            auto& files = lists[ListKey(kind.name, true)];
            const Json::ArrayView names = *index.Root().AsObject()->Find(kind.member)->AsArray();
            for (const Json::Value name : names) {
                files.emplace_back(*name.AsString());
                const std::string path = Utf8(folder / files.back());
                const std::string text = path == changed ? instead : ReadFile(kData / "content" / path);
                const Json::Document& document = documents.emplace(path, Need(Json::Parse(text))).first->second;
                records[{kind.name, files.back()}] = path;
                if (kind.id.empty()) continue;
                const std::string id = Text(*document.Root().AsObject(), kind.id);
                lists[kind.name].push_back(id);
                records[{kind.name, id}] = path;
            }
        }
    }

    Json::ObjectView Data(const std::string& path) const { return *documents.at(path).Root().AsObject(); }

    RecordAt At() const {
        return [this](const std::string& list, bool, const std::string_view value) -> std::optional<Json::ObjectView> {
            const auto found = records.find({list, std::string(value)});
            return found == records.end() ? std::nullopt : std::optional(Data(found->second));
        };
    }

    ListIds lists;
    std::map<std::string, Json::Document> documents;
    std::map<std::pair<std::string, std::string>, std::string> records;
};

// "member word value" of each problem; every word is one the editor has.
Said WordsOf(const Problems& problems) {
    Said said;
    for (const Problem& problem : problems) {
        const Phrase& phrase = std::get<Phrase>(problem.message);
        CHECK(Words::Foundation().Has(phrase.word));
        said.push_back(problem.member + " " + phrase.word);
        for (const auto& value : phrase.values) said.back() += " " + value.second;
    }
    return said;
}

const Field& FieldAt(const std::vector<Field>& fields, const std::string_view name) {
    const auto found = std::ranges::find(fields, name, &Field::name);
    REQUIRE(found != fields.end());
    return *found;
}

// What is wrong with one loot table's entry.
Said Entry(const std::string& entry) {
    const Description description = Example();
    const Content content(description);
    const Field& entries = FieldAt(FieldAt(description.FindRecord("loot_tables")->fields, "pools").fields.front().fields, "entries");
    return WordsOf(CheckValue(entries, Need(Json::Parse("[" + entry + "]")).Root(), content.lists, content.At()));
}

} // namespace

TEST_CASE("records: the contract's descriptions read, or do not, as its list says") {
    const auto cases = Need(Json::Parse(ReadFile(kData / "cases.json")));
    const std::string good = ReadFile(kData / "description.json");
    const Json::ArrayView all = *cases.Root().AsObject()->Find("descriptions")->AsArray();
    int read = 0;
    for (const Json::Value value : all) {
        const Json::ObjectView one = *value.AsObject();
        CAPTURE(Text(one, "why"));
        const auto description = ParseDescription(Instead(good, Text(one, "written"), Text(one, "instead")));
        CHECK(description.has_value() == *one.Find("reads")->AsBool());
        ++read;
    }
    CHECK(read > 0);
}

TEST_CASE("records: the contract's values are taken, or not and where, as its list says") {
    const Description description = Example();
    const Content content(description);
    for (const RecordKind& kind : description.records) {
        for (const std::string& file : content.lists.at(ListKey(kind.name, true))) {
            CAPTURE(file);
            CHECK(WordsOf(CheckValues(kind.fields, content.Data(content.records.at({kind.name, file})), content.lists, content.At())) == Said{});
        }
    }
    const auto cases = Need(Json::Parse(ReadFile(kData / "cases.json")));
    const Json::ArrayView all = *cases.Root().AsObject()->Find("values")->AsArray();
    int read = 0;
    for (const Json::Value value : all) {
        const Json::ObjectView one = *value.AsObject();
        CAPTURE(Text(one, "why"));
        const std::string file = Text(one, "file");
        const Content changed(description, file, Instead(ReadFile(kData / "content" / file), Text(one, "written"), Text(one, "instead")));
        const Problems wrong = CheckValues(description.FindRecord(Text(one, "record"))->fields, changed.Data(file), changed.lists, changed.At());
        CHECK(wrong.empty() == *one.Find("tool")->AsBool());
        if (!wrong.empty()) {
            CHECK(wrong.size() == 1);
            CHECK(wrong.front().member == Text(one, "member"));
        }
        ++read;
    }
    CHECK(read > 0);
}

TEST_CASE("records: a description's kinds of data are there to use") {
    const Description description = Example();
    REQUIRE(description.records.size() == 4);
    const RecordKind& items = *description.FindRecord("items");
    CHECK(items.label == LocalText{"アイテム", "Items"});
    CHECK(items.index == "items/items.json");
    CHECK(items.newFile == "items/{id}/item.json");
    CHECK(items.id == "id");
    CHECK(items.title == "name");
    CHECK(items.registerId == "example.item.{id}");
    CHECK_FALSE(items.referencedFirst);
    const Field& weapon = FieldAt(items.fields, "weapon");
    CHECK(weapon.byFile);
    CHECK(weapon.list == "weapons");
    CHECK(FieldAt(items.fields, "name").line == "item.{id}.name");
    CHECK(FieldAt(items.fields, "container").unique == "name");
    const RecordKind& weapons = *description.FindRecord("weapons");
    CHECK(weapons.id.empty());
    CHECK(weapons.newFile.empty());
    REQUIRE(weapons.titleOf.has_value());
    CHECK(weapons.titleOf->record == "items");
    const RecordKind& tables = *description.FindRecord("loot_tables");
    CHECK(tables.referencedFirst);
    const Field& entries = FieldAt(FieldAt(tables.fields, "pools").fields.front().fields, "entries");
    CHECK(entries.chances == "weight");
    const Field& entry = entries.fields.front();
    REQUIRE(entry.cases.size() == 3);
    CHECK(entry.cases[2].by == "nothing");
    CHECK(FieldAt(entry.cases[0].fields, "rounds").when ==
          std::vector<Step>{{"item", "items"}, {"weapon", "weapons", true}, {"rules", ""}, {"magazine", ""}});
    CHECK(description.FindRecord("maps") == nullptr);
}

TEST_CASE("records: a kind may have no page, and a yes or no that may be left out says what it is then") {
    for (const RecordKind& kind : Example().records) CHECK(kind.hasPage);
    const Description description = Written(R"("name": "weapons",)", R"("name": "weapons", "page": false,)");
    CHECK_FALSE(description.FindRecord("weapons")->hasPage);
    CHECK(description.FindRecord("items")->hasPage);

    const std::string automatic = R"("en": "Automatic"},)";
    const auto unwritten = [](const Description& of) { return FieldAt(FieldAt(of.FindRecord("weapons")->fields, "rules").fields, "automatic").unwritten; };
    CHECK_FALSE(unwritten(Example()).has_value());
    CHECK(unwritten(Written(automatic, automatic + R"( "optional": true, "unwritten": true,)")) == true);
    CHECK(unwritten(Written(automatic, automatic + R"( "optional": true, "unwritten": false,)")) == false);
    const auto refused = ParseDescription(Instead(ReadFile(kData / "description.json"), automatic, automatic + R"( "unwritten": true,)"));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().detail.ends_with("automatic.unwritten"));
}

TEST_CASE("records: a kind of one file, how loud its sounds are, and what of that an older or newer description does not say") {
    const auto described = [](const std::string& played, const std::string& groups = {}) {
        return Written("\"records\": [", groups + "\"records\": [" + played + ",");
    };
    const auto played = [](const std::string& volume, const std::string& files = R"({"file": "audio/played.json"})") {
        return R"({"name": "played", "label": {"ja": "効果音", "en": "Sounds"}, "files": )" + files + R"(, "fields": [
            {"name": "clip", "type": "reference", "label": {"ja": "音", "en": "Sound"}, "list": "loot_tables", "listen": {"volume": "volume", "group": "group"}},
            {"name": "volume", "type": ")" + volume + R"(", "label": {"ja": "音量", "en": "Volume"}}, {"name": "group", "type": "text", "label": {"ja": "組", "en": "Group"}},
            {"name": "groups", "type": "group", "label": {"ja": "組", "en": "Groups"}, "fields": []}]})";
    };
    const std::string groups = R"("sound_groups": {"record": "played", "field": "groups"}, )";
    const Description description = described(played("number"), groups);
    REQUIRE(description.records.size() == 5);
    const RecordKind& kind = *description.FindRecord("played");
    CHECK(kind.file == "audio/played.json");
    CHECK(kind.Page() == "audio/played.json");
    CHECK(kind.index.empty());
    CHECK(description.FindRecord("items")->Page() == "items/items.json");
    REQUIRE(FieldAt(kind.fields, "clip").listen.has_value());
    CHECK(FieldAt(kind.fields, "clip").listen->volume == "volume");
    CHECK(FieldAt(kind.fields, "clip").listen->group == "group");
    REQUIRE(description.soundGroups.has_value());
    CHECK(description.soundGroups->record == "played");
    CHECK(description.soundGroups->field == "groups");

    CHECK_FALSE(Example().soundGroups.has_value());
    CHECK_FALSE(FieldAt(described(played("loudness")).FindRecord("played")->fields, "clip").listen.has_value());
    const Description newer = described(played("number", R"({"found": "audio"})"), groups);
    CHECK(newer.FindRecord("played") == nullptr);
    CHECK_FALSE(newer.soundGroups.has_value());
}

TEST_CASE("records: what this editor does not know is left out, or shown as written, and the rest reads") {
    const Description ordered = Written("\"referenced_first\"", "\"by_name\"");
    CHECK(ordered.FindRecord("loot_tables") == nullptr);
    CHECK(ordered.records.size() == 3);
    // Its ids are still in the list an older editor knows.
    CHECK(ordered.FindKind("chests")->FindField("table")->type == FieldType::Reference);

    // What refers to a kind that is left out, and what depends on it.
    const Description noItems = Written("\"files\": {\"index\": \"items/items.json\"", "\"files\": {\"found\": \"items/items.json\"");
    const Field& offers = FieldAt(noItems.FindRecord("merchants")->fields, "offers");
    const Field& given = FieldAt(offers.fields.front().fields, "items").fields.front();
    for (const std::string_view name : {"item", "rounds", "count"}) {
        CHECK(FieldAt(given.fields, name).type == FieldType::Raw);
        CHECK(FieldAt(given.fields, name).optional);
    }
    CHECK_FALSE(noItems.FindRecord("weapons")->titleOf.has_value());

    const Description numbered = Written("\"written\": \"file\"", "\"written\": \"number\"");
    CHECK(FieldAt(numbered.FindRecord("items")->fields, "weapon").type == FieldType::Raw);
    CHECK_FALSE(numbered.FindRecord("weapons")->titleOf.has_value());
    const Field& content = *numbered.FindKind("pickups")->FindField("content");
    CHECK(FieldAt(content.cases[0].fields, "rounds").type == FieldType::Raw);
    CHECK(FieldAt(content.cases[0].fields, "count").type == FieldType::Integer);

    // A title, and what the ones of a list are told apart or weighed by.
    const Description titled = Written(R"("name", "type": "text", "label": {"ja": "名前", "en": "Name"}, "min_bytes": 1},)",
                                       R"("name", "type": "newer", "label": {"ja": "名前", "en": "Name"}, "min_bytes": 1},)");
    CHECK(titled.FindRecord("merchants")->title.empty());
    (void)Written(R"("type": "span", "label": {"ja": "引く回数", "en": "Rolls"}, "min": 0,)", R"("type": "newer", "label": {"ja": "引く回数", "en": "Rolls"}, "min": 65,)");
    const Description weighed = Written(R"({"name": "weight", "type": "integer")", R"({"name": "weight", "type": "share")");
    CHECK(FieldAt(FieldAt(weighed.FindRecord("loot_tables")->fields, "pools").fields.front().fields, "entries").chances.empty());
    const Description named = Written(R"({"name": "name", "type": "id")", R"({"name": "name", "type": "uuid")");
    CHECK(FieldAt(named.FindRecord("items")->fields, "container").unique.empty());

    // Two languages are wanted of what a record says too.
    CHECK(Written(R"({"ja": "口径", "en": "Caliber"})", R"({"ja": "口径"})").untranslated ==
          std::vector<std::string>{"weapons.rules.magazine.caliber.label.en"});
}

TEST_CASE("assets: a description's kinds of raw material are there to use, and a game from before them has none") {
    const Description description = Example();
    CHECK(description.untranslated.empty());
    REQUIRE(description.assets.size() == 3);
    const AssetKind& model = description.assets[0];
    CHECK((model.holds == AssetHolds::Model && !model.canAdd && model.pictures->id == "example.picture.{owner}.{name}" && !model.sounds));
    const AssetKind& clip = description.assets[1];
    CHECK((clip.holds == AssetHolds::Clips && clip.canAdd && clip.isPrivate && clip.owner.en == "Held thing" && clip.moves == Said{"held_model"}));
    CHECK((clip.markers->events.front().event == "load" && clip.markers->events.front().once && clip.markers->events.front().help.en == "The sound is timed to it"));
    CHECK((clip.sounds->groups == Said{"effects"} && clip.sounds->events.front().event == "fire" && !clip.sounds->events.front().once));
    CHECK((description.assets[2].holds == AssetHolds::Sound && description.assets[2].owner.Empty() && !description.assets[2].isPrivate));

    for (const std::string_view path : {"weapons/nailer/held/models/a.fbx", "weapons/nailer/held/pictures/a.png", "weapons/nailer/held/clips/a.fbx",
                                        "weapons/nailer/held/events.json", "weapons/nailer/held/sounds.json", "weapons/nailer/held/nailer_held.json", "audio/a.wav"}) {
        CHECK_MESSAGE(description.IsAssetFile(path), path);
    }
    for (const std::string_view path : {"weapons/nailer/weapon.json", "weapons/nailer/held/smith_held.json", "weapons/a/nailer/held/events.json", "weapons//held/events.json",
                                        "weapons/nailer/held/events.json.bak", "weapons/nailer/held/models/", "audio/more/a.wav", "audio", "audio/played.json", "loot/kit.json"}) {
        CHECK_FALSE_MESSAGE(description.IsAssetFile(path), path);
    }
    CHECK(OwnerIn(clip.place.path, "weapons/nailer/held/clips/a.fbx") == "nailer");
    CHECK(OwnerIn("audio/{file}", "audio/a.wav") == "");
    const auto files = description.SoundingWith("weapons/smith/held/smith_held.json");
    REQUIRE(files.has_value());
    CHECK((files->markers.path == "weapons/smith/held/events.json" && files->markers.id == "example.events.smith"));
    CHECK((files->sounds.path == "weapons/smith/held/sounds.json" && files->sounds.id == "example.sounds.smith"));
    CHECK_FALSE(description.SoundingWith("weapons/smith/held/clips/a.fbx").has_value());

    CHECK(Written("\"holds\": \"model\"", "\"holds\": \"later\"").assets.front().moves.empty());
    const Description before = Written("\"assets\": {", "\"later\": {");
    CHECK((before.assets.empty() && !before.IsAssetFile("audio/a.wav") && before.records.size() == description.records.size()));
}

TEST_CASE("records: what is wrong in a part of a kind is refused, and what comes after a part is read") {
    const std::string good = ReadFile(kData / "description.json");
    const auto refusedAt = [&](const std::string& written, const std::string& instead) {
        const auto read = ParseDescription(Instead(good, written, instead));
        return read ? "read" : read.error().detail;
    };
    const std::string title = R"("title_of": {"record": "items", "field": "weapon"},)";
    CHECK(refusedAt(title, R"("title_of": {"record": "items", "field": "gone"},)") == "weapons.title_of");
    const Description registered = Written(title, title + R"( "register": {"type": "text", "id": "example.weapon.{id}"},)");
    CHECK(registered.FindRecord("weapons")->registerId == "example.weapon.{id}");
    CHECK(refusedAt(R"("initial": [1, 1], "when": "item.stack")", R"("initial": [0, 1], "when": "item.stack")") != "read");
    CHECK(refusedAt(R"(, "line": "{id}.greeting")", "") != "read");
    CHECK(StartValue(FieldAt(Written(R"("line": "{id}.greeting")", R"("line": "{id}.greeting", "initial": {"line": "a", "text": "b"})")
                                 .FindRecord("merchants")->fields, "greeting"), {}).has_value());
}

TEST_CASE("records: what an older editor could not read is refused in a map's fields") {
    const std::string good = ReadFile(kData / "description.json");
    const std::string table = R"({"name": "table", "type": "reference", "label": {"ja": "ドロップ表", "en": "Loot table"}, "list": "loot_tables"}
      ]
    })";
    const auto refusedAt = [&](const std::string& instead) {
        const std::string field = R"({"name": "table", "type": "reference", "label": {"ja": "a", "en": "a"}, )" + instead + "}";
        const auto read = ParseDescription(Instead(good, table, field + "\n      ]\n    }"));
        return read ? "read" : read.error().detail;
    };
    CHECK(refusedAt(R"("list": "loot_tables")") == "read");
    CHECK(refusedAt(R"("list": "items")") == "chests.table");
    CHECK(refusedAt(R"("list": "weapons", "written": "file")") == "chests.table");
    CHECK(refusedAt(R"("list": "loot_tables", "when": "yaw")") == "chests.table");
    const auto inGroup = ParseDescription(Instead(good, table, R"({"name": "table", "type": "reference", "label": {"ja": "a", "en": "a"}, "list": "loot_tables"},
        {"name": "more", "type": "group", "label": {"ja": "a", "en": "a"}, "fields": [{"name": "item", "type": "reference", "label": {"ja": "a", "en": "a"}, "list": "items"}]}
      ]
    })"));
    REQUIRE_FALSE(inGroup.has_value());
    CHECK(inGroup.error().detail == "chests.more.item");
}

TEST_CASE("records: a value that is more than one is checked in each of its parts") {
    CHECK(Entry(R"({"weight": 1, "nothing": true})") == Said{});
    CHECK(Entry(R"({"weight": 1})") == Said{"entries[0] check.case"});
    CHECK(Entry(R"({"weight": 1, "item": "nails", "count": [1, 2], "nothing": true})") == Said{"entries[0] check.case"});
    CHECK(Entry(R"({"weight": 1, "nothing": true}, {"nothing": true})") == Said{"entries[1].weight check.missing"});
    CHECK(Entry("") == Said{"entries check.few 1"});
    CHECK(Entry("5") == Said{"entries[0] check.type"});
    CHECK(Entry(R"({"weight": 1, "item": "nails", "count": [2, 2]})") == Said{});
    CHECK(Entry(R"({"weight": 1, "item": "nails", "count": [2, 1]})") == Said{"entries[0].count check.span"});
    CHECK(Entry(R"({"weight": 1, "item": "nails", "count": [0, 1]})") == Said{"entries[0].count check.min 1"});
    CHECK(Entry(R"({"weight": 1, "item": "nails", "count": [1, 2.0]})") == Said{"entries[0].count check.whole"});
    CHECK(Entry(R"({"weight": 1, "item": "nails", "count": [1]})") == Said{"entries[0].count check.type"});

    // A list has at most what it says, and no two of one name: the later one is wrong.
    Field names = FieldAt(Example().FindRecord("items")->fields, "container");
    names.max = 2;
    const auto wrong = [&](const std::string& value) { return WordsOf(CheckValue(names, Need(Json::Parse(value)).Root(), {})); };
    const std::string a = R"({"name": "a", "kind": "pack"})";
    const std::string b = R"({"name": "b", "kind": "pack"})";
    CHECK(wrong("[" + a + "," + b + "]") == Said{});
    CHECK(wrong("[" + a + "," + a + "]") == Said{"container[1].name check.twice a"});
    CHECK(wrong("[" + a + "," + b + "," + a + "]") == Said{"container check.many 2"});

    const Field name = FieldAt(Example().FindRecord("items")->fields, "name");
    const auto said = [&](const std::string& value) { return WordsOf(CheckValue(name, Need(Json::Parse(value)).Root(), {})); };
    CHECK(said(R"({"line": "item.a.name", "text": "A"})") == Said{});
    CHECK(said(R"({"line": "", "text": 5})") == Said{"name.line check.short", "name.text check.type"});
    CHECK(said(R"({"text": ")" + std::string(129, 'a') + "\"}") == Said{"name.line check.missing", "name.text check.long"});
    CHECK(said("\"A\"") == Said{"name check.type"});
}

TEST_CASE("records: a field that depends on another record is there when that has what it needs, and only then") {
    CHECK(Entry(R"({"weight": 1, "item": "nailer", "rounds": [0, 3]})") == Said{});
    CHECK(Entry(R"({"weight": 1, "item": "nailer"})") == Said{"entries[0].rounds check.missing"});
    CHECK(Entry(R"({"weight": 1, "item": "nails", "rounds": [0, 3], "count": [1, 1]})") == Said{"entries[0].rounds check.not_here"});
    CHECK(Entry(R"({"weight": 1, "item": "pack"})") == Said{});
    CHECK(Entry(R"({"weight": 1, "table": "kit", "count": [1, 1]})") == Said{"entries[0].count check.not_here"});
    // One that is not there is wrong itself: nothing is said about what depends on it, but a value is still a value.
    CHECK(Entry(R"({"weight": 1, "item": "gone", "rounds": [3, 0]})") ==
          Said{"entries[0].item check.reference gone", "entries[0].rounds check.span"});

    // As long as nobody says what the records are.
    const Description description = Example();
    const Field& content = *description.FindKind("pickups")->FindField("content");
    CHECK(CheckValue(content, Need(Json::Parse(R"({"item": "nailer"})")).Root(), {}).empty());
}

TEST_CASE("records: a field that may be left out can depend on one beside it that may be too") {
    const std::string container = R"({"name": "container", "type": "list")";
    const Description description = Written(container, R"({"name": "ammo", "type": "group", "label": {"ja": "弾薬", "en": "Ammo"}, "optional": true, "when": "stack", "fields": [
          {"name": "caliber", "type": "text", "label": {"ja": "口径", "en": "Caliber"}, "min_bytes": 1}]},
        )" + container);
    const std::vector<Field> fields{FieldAt(description.FindRecord("items")->fields, "stack"), FieldAt(description.FindRecord("items")->fields, "ammo")};
    const auto wrong = [&](const std::string& data) {
        const Json::Document document = Need(Json::Parse(data));
        return WordsOf(CheckValues(fields, *document.Root().AsObject(), {}));
    };
    CHECK(wrong("{}") == Said{});
    CHECK(wrong(R"({"stack": 5})") == Said{});
    CHECK(wrong(R"({"stack": 5, "ammo": {"caliber": "nail"}})") == Said{});
    CHECK(wrong(R"({"stack": 5, "ammo": {}})") == Said{"ammo.caliber check.missing"});
    CHECK(wrong(R"({"ammo": {"caliber": "nail"}})") == Said{"ammo check.not_here"});
}

TEST_CASE("records: a field that two cases have is the one of the case the value is in") {
    const std::string nothing = R"({"name": "nothing", "type": "mark", "label": {"ja": "何も出ない", "en": "Nothing"}})";
    const Description both = Written(nothing, nothing + R"(, {"name": "count", "type": "integer", "label": {"ja": "個数", "en": "Count"}, "initial": 1})");
    const auto data = Need(Json::Parse(R"({"pools": [{"entries": [{"nothing": true, "count": 2}, {"item": "nails", "count": [1, 2]}]}]})"));
    const std::vector<Field>& fields = both.FindRecord("loot_tables")->fields;
    const Field* const ofNothing = FindField(fields, data.Root(), "pools[0].entries[0].count");
    const Field* const ofItem = FindField(fields, data.Root(), "pools[0].entries[1].count");
    REQUIRE(ofNothing != nullptr);
    REQUIRE(ofItem != nullptr);
    CHECK(ofNothing->type == FieldType::Integer);
    CHECK(ofItem->type == FieldType::Span);
    CHECK(FindValue(data.Root(), "pools[0].entries[1].count[1]").has_value());
    for (const std::string_view none : {"pools[0].entries[2]", "pools[0].entries[0].count[0]", "pools.entries"}) CHECK_FALSE(FindValue(data.Root(), none).has_value());
}

TEST_CASE("records: a number has no more decimals than its field, however it is written") {
    Field field;
    field.name = "damage";
    field.type = FieldType::Number;
    field.decimals = 3;
    const auto wrong = [&](const std::string& value) { return WordsOf(CheckValue(field, Need(Json::Parse(value)).Root(), {})); };
    for (const std::string value : {"16.1", "2.01", "1.001", "16.1250", "1.6125e1", "4294967.295", "-0.5", "7"}) CHECK(wrong(value) == Said{});
    CHECK(wrong("16.1255") == Said{"damage check.decimals 3"});
    CHECK(wrong("0.0001") == Said{"damage check.decimals 3"});
    field.decimals = 0;
    CHECK(wrong("7.0") == Said{});
    CHECK(wrong("7.5") == Said{"damage check.decimals 0"});
}

TEST_CASE("records: a new thing starts with the first case, as many as a list must have, and what depends on them") {
    const Description description = Example();
    const Content content(description);
    const Kind& pickup = *description.FindKind("pickups");
    const auto made = [&](const std::string& item) {
        ListIds lists = content.lists;
        lists["items"] = {item};
        return Need(NewValues(pickup, {}, lists, content.At()));
    };
    const std::string at = R"({"at":[0.0,0.0,0.0],"yaw":0,"content":)";
    CHECK(made("nailer") == at + R"({"item":"nailer","rounds":0}})");
    CHECK(made("nails") == at + R"({"item":"nails","count":1}})");
    CHECK(made("pack") == at + R"({"item":"pack"}})");
    CHECK(std::get<Phrase>(WhyNoNew(pickup, {})->message) == Phrase{"place.list", {{"list", "items"}}});
    CHECK(WhyNoNew(pickup, {})->member == "content.item");
    CHECK(NewValues(pickup, {.at = {std::nan(""), 0, 0}}, content.lists, content.At()).error().detail == "pickups");

    const Field& pools = FieldAt(description.FindRecord("loot_tables")->fields, "pools");
    const auto pool = StartValue(pools, content.lists, content.At());
    REQUIRE(pool.has_value());
    CHECK(CheckValue(pools, Need(Json::Parse(*pool)).Root(), content.lists, content.At()).empty());
    CHECK_FALSE(StartValue(FieldAt(description.FindRecord("items")->fields, "name"), {}).has_value());
    // One that would be none of its cases is no start, and a new thing says why.
    CHECK_FALSE(StartValue(*pickup.FindField("content"), {}).has_value());
    const Description noItems = Written("\"files\": {\"index\": \"items/items.json\"", "\"files\": {\"found\": \"items/items.json\"");
    const auto why = WhyNoNew(*noItems.FindKind("pickups"), content.lists, content.At());
    REQUIRE(why.has_value());
    CHECK(why->member == "content.item");
    CHECK(NewValues(*noItems.FindKind("pickups"), {}, content.lists, content.At()).error().detail == "pickups.content.item");
    // Two that may not be the same would both start as the one.
    Field slots = FieldAt(description.FindRecord("items")->fields, "container");
    CHECK(StartValue(slots, {}).has_value());
    // One more has the next name none has.
    const std::string start = *StartValue(slots.fields.front(), {});
    const auto next = [&](const std::string& names) {
        const auto rows = Need(Json::Parse(names));
        const auto row = Need(Json::Parse(*StartRow(slots, rows.Root(), start)));
        return std::string(*row.Root().AsObject()->Find("name")->AsString());
    };
    CHECK(StartRow(slots, {}, start) == start);
    for (const auto& [names, name] : std::vector<std::pair<std::string, std::string>>{
             {"[]", "slot_1"}, {R"([{"name": "slot_1"}])", "slot_2"}, {R"([{"name": "pack_18"}])", "pack_19"}, {R"([{"name": "pack_99"}])", "pack_100"},
             {R"([{"name": "slot_1"}, {"name": "back"}])", "slot_2"}, {R"([{"name": "a_3"}, {"name": "a_1"}, {"name": "a_2"}])", "a_4"}, {R"([{"name": "9"}])", "10"},
             {R"([{"name": "a_09"}])", "a_10"}, {R"([3, {"name": 4}])", "slot_1"}}) {
        CAPTURE(names);
        CHECK(next(names) == name);
    }
    slots.min = 2;
    CHECK_FALSE(StartValue(slots, {}).has_value());
    Field much;
    much.type = FieldType::Integer;
    much.min = 1000000;
    CHECK(StartValue(much, {}) == "1000000");
    Field span;
    span.type = FieldType::Span;
    span.min = 2;
    CHECK(StartValue(span, {}) == "[2, 2]");
    Field mark;
    mark.type = FieldType::Mark;
    CHECK(StartValue(mark, {}) == "true");
}

TEST_CASE("records: a thing made another case has that one's fields and keeps what is no case's") {
    const Description description = Example();
    const Content content(description);
    const Field& entries = FieldAt(FieldAt(description.FindRecord("loot_tables")->fields, "pools").fields.front().fields, "entries").fields.front();
    const auto made = [&](const std::string& entry, const std::size_t to, const ListIds& lists) {
        return AsCase(entries, Need(Json::Parse(entry)).Root(), entries.cases[to], lists, content.At());
    };
    const std::string item = R"({"weight": 60, "item": "nails", "count": [10, 40], "later": 1.50})";
    CHECK(made(item, 1, content.lists) == R"({"weight":60,"later":1.50,"table":")" + content.lists.at("loot_tables").front() + "\"}");
    CHECK(made(item, 2, content.lists) == R"({"weight":60,"later":1.50,"nothing":true})");
    CHECK_FALSE(made(item, 1, {}).has_value()); // no table to name
    ListIds nailer = content.lists;
    nailer["items"] = {"nailer"};
    CHECK(made(R"({"weight": 5, "nothing": true})", 0, nailer) == R"({"weight":5,"item":"nailer","rounds":[0,0]})");
    CHECK(made("5", 2, content.lists) == R"({"nothing":true})");
}

TEST_CASE("records: the rows of a list that are one of several have names of their own, and keep what the next case has too") {
    const std::string offers = R"("unique": "id", "of": {"type": "group", "label": {"ja": "品物", "en": "Offer"}, "fields": [)";
    const auto number = [](const std::string& name) { return R"({"name": ")" + name + R"(", "type": "number", "label": {"ja": "a", "en": "a"}, "initial": 1.5})"; };
    // A blow round or straight; both have how high it is.
    const std::string cases = R"("cases": [{"by": "round", "label": {"ja": "円", "en": "Round"}, "fields": [)" + number("round") + "," + number("high") +
                              R"(]}, {"by": "straight", "label": {"ja": "直線", "en": "Straight"}, "fields": [)" + number("straight") + "," + number("high") + "]}], ";
    const std::string made = Instead(offers, "\"type\": \"group\", ", "\"type\": \"one_of\", " + cases);
    const Description description = Written(offers, made);
    const Field& list = FieldAt(description.FindRecord("merchants")->fields, "offers");
    CHECK(list.unique == "id");
    const Field& row = list.fields.front();
    const auto as = [&](const std::string& written, const std::size_t to) { return AsCase(row, Need(Json::Parse(written)).Root(), row.cases[to], {}, {}); };
    CHECK(as(R"({"id": "slam", "round": 2, "high": 7})", 1) == R"({"id":"slam","high":7,"straight":1.5})");
    CHECK(as(R"({"id": "slam", "round": 2})", 1) == R"({"id":"slam","straight":1.5,"high":1.5})");
    // Of another type there, what was written is not one of its own.
    const std::string asks = R"({"name": "high", "type": "boolean", "label": {"ja": "a", "en": "a"}, "initial": true})";
    const Description other = Written(offers, Instead(made, number("straight") + "," + number("high"), number("straight") + "," + asks));
    const Field& mixed = FieldAt(other.FindRecord("merchants")->fields, "offers").fields.front();
    CHECK(AsCase(mixed, Need(Json::Parse(R"({"id": "slam", "round": 2, "high": 7})")).Root(), mixed.cases[1], {}, {}) == R"({"id":"slam","straight":1.5,"high":true})");

    // By what one case alone has, no two are told apart.
    const std::string text = ReadFile(kData / "description.json");
    CHECK_FALSE(ParseDescription(Instead(text, offers, Instead(made, R"("unique": "id")", R"("unique": "round")"))).has_value());
}

TEST_CASE("records: what depends on a member goes, comes or stays with it") {
    const Description description = Example();
    const Content content(description);
    const std::vector<Field>& fields = FieldAt(FieldAt(description.FindRecord("loot_tables")->fields, "pools").fields.front().fields, "entries").fields.front().cases[0].fields;
    const auto then = [&](const std::string& field, const std::string& entry, const std::string& member = "item") {
        return Following(FieldAt(fields, field), *Need(Json::Parse(entry)).Root().AsObject(), member, content.lists, content.At());
    };
    CHECK(then("count", R"({"item": "nailer", "count": [1, 2]})") == "null");
    CHECK_FALSE(then("rounds", R"({"item": "nailer", "rounds": [3, 4]})").has_value());
    CHECK(then("rounds", R"({"item": "nailer"})") == "[0,0]");
    CHECK_FALSE(then("count", R"({"item": "nailer"})").has_value());
    CHECK_FALSE(then("count", R"({"item": "gone", "count": [1, 2]})").has_value()); // whether it belongs is not known
    CHECK_FALSE(then("count", R"({"item": "nailer", "count": [1, 2]})", "weight").has_value());
    CHECK_FALSE(then("item", R"({"item": "nailer"})").has_value());
    CHECK(then("count", R"({"count": [1, 2]})") == "null");
    const auto mayBe = [&](const std::string& field, const std::string& entry) {
        return MayBeIn(FieldAt(fields, field), *Need(Json::Parse(entry)).Root().AsObject(), content.At());
    };
    CHECK(mayBe("rounds", R"({"item": "nailer"})"));
    CHECK_FALSE(mayBe("count", R"({"item": "nailer"})"));
    CHECK(mayBe("count", R"({"item": "gone"})"));
    Field optional = FieldAt(fields, "rounds");
    optional.optional = true;
    CHECK_FALSE(Following(optional, *Need(Json::Parse(R"({"item": "nailer"})")).Root().AsObject(), "item", content.lists, content.At()).has_value());
}

TEST_CASE("records: what depends on another does so wherever the two are written") {
    // b is there with a, c with b: written the other way around.
    const auto text = [](const std::string& name, const std::string& more) {
        return R"({"name": ")" + name + R"(", "type": "integer", "label": {"ja": "a", "en": "a"}, "initial": 1)" + more + "}";
    };
    const std::string group = R"({"name": "g", "type": "group", "label": {"ja": "a", "en": "a"}, "fields": [)" + text("c", R"(, "when": "b")") + "," +
                              text("b", R"(, "when": "a")") + "," + text("a", "") + "]}";
    const std::string at = R"("fields": [
        {"name": "id", "type": "id", "label": {"ja": "ID", "en": "Id"}, "max_bytes": 64},
        {"name": "name", "type": "text")";
    const Description description = Written(at, Instead(at, "\"fields\": [", "\"fields\": [" + group + ","));
    const Field& made = FieldAt(description.FindRecord("merchants")->fields, "g");
    CHECK(StartValue(made, {}) == R"({"a":1,"b":1,"c":1})");

    // What only one case has may depend on what they all have.
    const Description shared = Written(R"("initial": [1, 1], "when": "item.stack")", R"("initial": [1, 1], "when": "weight")");
    const Field& entries = FieldAt(FieldAt(shared.FindRecord("loot_tables")->fields, "pools").fields.front().fields, "entries");
    CHECK(FieldAt(entries.fields.front().cases[0].fields, "count").when == std::vector<Step>{{"weight", ""}});

    // The weapons are read before the items: their title is lost all the same when the items' field turns out to depend on
    // what this editor does not know, and with it what goes on through that field.
    const Description raw = Written(R"({"name": "weapon", "type": "reference", )",
        R"({"name": "later", "type": "newer", "label": {"ja": "a", "en": "a"}}, {"name": "weapon", "type": "reference", "when": "later.x", )");
    CHECK(FieldAt(raw.FindRecord("items")->fields, "weapon").type == FieldType::Raw);
    CHECK_FALSE(raw.FindRecord("weapons")->titleOf.has_value());
    CHECK(FieldAt(raw.FindKind("pickups")->FindField("content")->cases[0].fields, "rounds").type == FieldType::Raw);

    // So is a field written before the one it goes through, where nothing else depends on either.
    const std::string container = R"({"name": "container", "type": "list")";
    const Description before = Written(container, R"({"name": "early", "type": "integer", "label": {"ja": "a", "en": "a"}, "when": "middle.x"},
        {"name": "middle", "type": "group", "label": {"ja": "a", "en": "a"}, "when": "late.y", "fields": [{"name": "x", "type": "integer", "label": {"ja": "a", "en": "a"}}]},
        {"name": "late", "type": "newer", "label": {"ja": "a", "en": "a"}}, )" + container);
    CHECK(FieldAt(before.FindRecord("items")->fields, "middle").type == FieldType::Raw);
    CHECK(FieldAt(before.FindRecord("items")->fields, "early").type == FieldType::Raw);
}
