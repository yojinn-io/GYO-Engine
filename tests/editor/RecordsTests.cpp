// The files of a game's data: changing one, and what all of them say together (contract/data is the example).
#include "editor/data/DataFile.hpp"
#include "editor/data/Records.hpp"

#include "TestSupport.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace editor;
using namespace editor::data;
using namespace editor_tests;
namespace fs = std::filesystem;

namespace {

// The example as a project of its own, with a map that has a chest and two things to pick up.
struct Example final {
    explicit Example(const std::string& name) : root(WorkFolder(name)) {
        fs::copy(kContract / "data/content", root / "content", fs::copy_options::recursive);
        WriteFile(root / "editor/description.json", ReadFile(kContract / "data/description.json"));
        Write("maps/arenas.json", R"({"version": 1, "arenas": ["town.json"]})");
        Write("maps/town.json", R"({"id": "town", "map": "example.map.town", "scene": "scenes/town.json"})");
        Write("scenes/town.json", R"({"version": 1, "objects": [
            {"id": 801, "set": "chests", "data": {"at": [1, 0, 1], "yaw": 0, "table": "crate"}},
            {"id": 201, "set": "pickups", "data": {"at": [2, 0, 1], "yaw": 0, "content": {"item": "nails", "count": 5}}},
            {"id": 202, "set": "pickups", "data": {"at": [3, 0, 1], "yaw": 0, "content": {"table": "kit"}}}]})");
        Write("characters/player/character.json", R"({"body": {"height": 1.8, "radius": 0.35}})");
        Write("content.json", R"({"version": 1, "catalogs": ["asset_catalog.json"]})");
        Write("asset_catalog.json", R"({"version": 1, "assets": []})");
    }

    void Write(const std::string& path, const std::string& text) const { WriteFile(root / "content" / path, text); }
    void Change(const std::string& path, const std::string& written, const std::string& instead) const {
        std::string text = ReadFile(root / "content" / path);
        const std::size_t at = text.find(written);
        REQUIRE(at != std::string::npos);
        Write(path, text.replace(at, written.size(), instead));
    }
    Records Read() const {
        return Records::Read(std::make_shared<const Project>(Need(OpenProject(Utf8(root)))));
    }

    fs::path root;
};

std::shared_ptr<const FileContent> Of(const std::string& text) { return Need(FileContent::Read(text, "test")); }

std::vector<std::string> Uses(const Records& all, const std::string& kind, const std::string& id) {
    const Entry* entry = all.Find(kind, id, kind == "weapons");
    REQUIRE(entry != nullptr);
    std::vector<std::string> said;
    for (const Use& use : all.UsesOf(*entry)) {
        said.push_back(use.path + (use.object ? "#" + std::to_string(*use.object) : "") + " " + use.member);
    }
    return said;
}

std::string Title(const Records& all, const std::string& kind, const std::string& value) {
    const Entry* entry = all.Find(kind, value, kind == "weapons");
    REQUIRE(entry != nullptr);
    return all.TitleOf(*entry);
}

// "path member word", in order.
std::vector<std::string> Wrong(const Records& all) {
    std::vector<std::string> said;
    for (const Problem& problem : all.Wrong()) {
        const auto* phrase = std::get_if<Phrase>(&problem.message);
        REQUIRE(phrase != nullptr);
        CHECK(Need(Words::Foundation().With(OwnWords())).Has(phrase->word));
        said.push_back(problem.path + " " + problem.member + " " + phrase->word);
    }
    return said;
}
using Said = std::vector<std::string>;

} // namespace

TEST_CASE("a file of data changes only where it is changed, and is its own text again when nothing is") {
    const std::string text = "{\"version\": 3,  \"later\": {\"x\": 1.50, \"y\": [1e2]},\n \"list\": [{\"a\": 1.0}, {\"a\": 2}], \"n\": 16.1250}";
    DataFile file = Need(DataFile::Read(text, "a.json"));
    CHECK(file.Write() == text);
    REQUIRE(file.Set({"list[1].a", "7"}).has_value());
    CHECK(file.Now()->Text() == R"({"version":3,"later":{"x":1.50,"y":[1e2]},"list":[{"a":1.0},{"a":7}],"n":16.1250})");
    CHECK(file.Write() != text);
    CHECK(Of(file.Write())->Text() == file.Now()->Text());

    // The same again is no step, and the way back is the file as it was, layout and all.
    REQUIRE(file.Set({"list[1].a", "7"}).has_value());
    CHECK(file.Undo());
    CHECK_FALSE(file.CanUndo());
    CHECK(file.Write() == text);
    CHECK(file.Redo());
    CHECK_FALSE(file.CanRedo());
    REQUIRE(file.Set({"list[1].a", "2"}).has_value());
    CHECK(file.Write() == text);
}

TEST_CASE("a place in a list is changed, added after the last, and taken out") {
    DataFile file = Need(DataFile::Read(R"({"rows": [1, [2, 3], {"in": [4]}]})", "a.json"));
    const auto after = [&](const std::string& member, const std::optional<std::string>& value) {
        const auto done = file.Set({member, value});
        return done ? file.Now()->Text() : std::string(ToString(done.error().code));
    };
    CHECK(after("rows[1][0]", "9") == R"({"rows":[1,[9,3],{"in":[4]}]})");
    CHECK(after("rows[2].in[1]", "5") == R"({"rows":[1,[9,3],{"in":[4,5]}]})");
    CHECK(after("rows[2].in[0]", std::nullopt) == R"({"rows":[1,[9,3],{"in":[5]}]})");
    CHECK(after("rows[0]", std::nullopt) == R"({"rows":[[9,3],{"in":[5]}]})");
    CHECK(after("rows[1].more.deep", "true") == R"({"rows":[[9,3],{"in":[5],"more":{"deep":true}}]})");
    const std::string now = file.Now()->Text();
    for (const std::string& nowhere : {"rows[3]", "rows[2].a", "rows[0][5]", "rows.[0]x", "rows[", "rows[x]", "rows[-1]", "none[0]", "rows[1][0]", "rows[0]x1]", "rows.a", "rows[0].a", "", "rows[1].", "rows[1]..a", ".rows"}) {
        CAPTURE(nowhere);
        CHECK(after(nowhere, "1") == "InvalidFormat");
        CHECK(file.Now()->Text() == now);
    }
    CHECK(after("rows[2]", std::nullopt) == "InvalidFormat");
    CHECK(after("rows[0]", "{") == "InvalidFormat");
    CHECK(file.Now()->Text() == now);
}

TEST_CASE("several changes are one step, and when one of them cannot be made none is") {
    DataFile file = Need(DataFile::Read(R"({"rows": [{"weight": 1}, {"weight": 3}], "kept": 1.0})", "a.json"));
    const std::uint64_t first = file.StepNumber();
    REQUIRE(file.Set(std::vector<Change>{{"rows[2]", "{\"weight\": 4}"}, {"rows[0].weight", "2"}, {"rows[1]", std::nullopt}}).has_value());
    CHECK(file.Now()->Text() == R"({"rows":[{"weight":2},{"weight":4}],"kept":1.0})");
    const std::uint64_t second = file.StepNumber();
    CHECK(second != first);
    CHECK_FALSE(file.Set(std::vector<Change>{{"kept", "2"}, {"rows[5]", "1"}}).has_value());
    CHECK(file.StepNumber() == second);
    CHECK(file.Undo());
    CHECK(file.StepNumber() == first);
    CHECK_FALSE(file.CanUndo());
    CHECK(file.Redo());
    CHECK(file.StepNumber() == second);
}

TEST_CASE("a file the game does not have yet is written as a changed one is, from its first step") {
    const DataFile file = DataFile::New(Of(R"({"version": 1, "id": "a", "none": [], "far": {}})"), "a.json");
    CHECK(file.Write() == "{\n  \"version\": 1,\n  \"id\": \"a\",\n  \"none\": [],\n  \"far\": {}\n}\n");
    CHECK_FALSE(file.CanUndo());
}

TEST_CASE("a changed file is written with what fits on one line on one") {
    DataFile file = Need(DataFile::Read(ReadFile(kContract / "data/content/loot/crate.json"), "loot/crate.json"));
    REQUIRE(file.Set({"pools[0].entries[0].weight", "50"}).has_value());
    CHECK(file.Write() == R"({
  "version": 1,
  "id": "crate",
  "pools": [
    {
      "rolls": [1, 3],
      "entries": [
        {"weight": 50, "item": "nails", "count": [10, 40]},
        {"weight": 15, "table": "kit"},
        {"weight": 5, "item": "pack"},
        {"weight": 20, "nothing": true}
      ]
    }
  ]
}
)");
    // Written once, only the line that is changed is another.
    DataFile again = Need(DataFile::Read(file.Write(), "loot/crate.json"));
    REQUIRE(again.Set({"pools[0].entries[1].weight", "16"}).has_value());
    std::string expected = file.Write();
    expected.replace(expected.find("15, \"table\""), 2, "16");
    CHECK(again.Write() == expected);
}

TEST_CASE("every record is found, by its id and by its file, and has a name for people") {
    const Example example("records-read");
    const Records all = example.Read();
    CHECK(Wrong(all) == Said{});
    REQUIRE(all.Of("items") != nullptr);
    CHECK(all.Of("items")->size() == 3);
    CHECK(all.Of("items")->front().path == "items/nailer/item.json");
    CHECK(all.Of("spells") == nullptr);
    CHECK(all.Find("items", "nails", false)->name == "nails/item.json");
    CHECK(all.Find("weapons", "hands/weapon.json", true)->path == "weapons/hands/weapon.json");
    CHECK(all.Find("weapons", "", false) == nullptr); // none of them has an id
    CHECK(all.Lists().at("loot_tables") == Said{"kit", "crate"});
    CHECK(all.Lists().at("weapons:files") == Said{"nailer/weapon.json", "hands/weapon.json"});

    CHECK(Title(all, "items", "nails") == "釘");             // a line
    CHECK(Title(all, "merchants", "smith") == "鍛冶屋");     // a text
    CHECK(Title(all, "loot_tables", "crate") == "crate");    // it has none
    CHECK(Title(all, "weapons", "nailer/weapon.json") == "ネイラー"); // the item's that is this weapon
    CHECK(Title(all, "weapons", "hands/weapon.json") == "hands/weapon.json");
}

TEST_CASE("what refers to a record: other records at any depth, and the things in the maps") {
    const Example example("records-uses");
    const Records all = example.Read();
    CHECK(Uses(all, "items", "nails") == Said{"loot/kit.json pools[1].entries[0].item", "loot/crate.json pools[0].entries[0].item",
                                              "merchants/smith/merchant.json offers[0].items[1].item", "scenes/town.json#201 content.item"});
    CHECK(Uses(all, "loot_tables", "kit") == Said{"loot/crate.json pools[0].entries[1].table", "scenes/town.json#202 content.table"});
    CHECK(Uses(all, "loot_tables", "crate") == Said{"scenes/town.json#801 table"});
    CHECK(Uses(all, "weapons", "nailer/weapon.json") == Said{"items/nailer/item.json weapon"});
    CHECK(Uses(all, "weapons", "hands/weapon.json") == Said{});
}

TEST_CASE("a name from others is the first one's in the index, and maps with one scene are one use") {
    const Example example("records-first");
    example.Change("items/items.json", "\"nails/item.json\"", "\"gold/item.json\", \"nails/item.json\"");
    example.Write("items/gold/item.json", R"({"version": 4, "id": "gold", "name": {"line": "item.gold.name", "text": "金のネイラー"}, "slots": ["pack"], "weapon": "nailer/weapon.json"})");
    example.Write("maps/arenas.json", R"({"version": 1, "arenas": ["town.json", "night.json"]})");
    example.Write("maps/night.json", R"({"id": "night", "map": "example.map.town", "scene": "scenes/town.json"})");
    CHECK(Title(example.Read(), "weapons", "nailer/weapon.json") == "ネイラー");
    CHECK(Uses(example.Read(), "loot_tables", "crate") == Said{"scenes/town.json#801 table"});
    example.Write("items/items.json", R"({"version": 1, "items": ["gold/item.json", "nailer/item.json", "nails/item.json", "pack/item.json"]})");
    CHECK(Title(example.Read(), "weapons", "nailer/weapon.json") == "金のネイラー");
}

TEST_CASE("a name from others is theirs by the field the kind says, and one that cannot be read has its file's") {
    const Example example("records-titles");
    example.Change("../editor/description.json", R"({"name": "weapon", "type": "reference")",
                   R"({"name": "spare", "type": "reference", "label": {"ja": "予備", "en": "Spare"}, "list": "weapons", "written": "file", "optional": true},
        {"name": "weapon", "type": "reference")");
    example.Change("items/items.json", "\"nailer/item.json\"", "\"gold/item.json\", \"nailer/item.json\"");
    example.Write("items/gold/item.json", R"({"version": 4, "id": "gold", "name": {"line": "item.gold.name", "text": "金"}, "slots": ["pack"], "spare": "nailer/weapon.json"})");
    CHECK(Uses(example.Read(), "weapons", "nailer/weapon.json") == Said{"items/gold/item.json spare", "items/nailer/item.json weapon"});
    CHECK(Title(example.Read(), "weapons", "nailer/weapon.json") == "ネイラー");

    example.Write("items/gold/item.json", "{");
    const Records all = example.Read();
    const Entry* const gold = all.Find("items", "gold/item.json", true);
    REQUIRE(gold != nullptr);
    CHECK(all.TitleOf(*gold) == "gold/item.json");
}

TEST_CASE("the records as they would be with some files changed; those that are here stay") {
    const Example example("records-with");
    const Records all = example.Read();
    const auto changed = [&](const std::string& path, const std::string& member, const std::string& value) {
        DataFile file = Need(DataFile::Read(ReadFile(example.root / "content" / path), path));
        REQUIRE(file.Set({member, value}).has_value());
        return file.Now();
    };
    // A copy that is only here, in an index that is only here, and a chest that has it.
    const Records with = all.With({{"loot/loot.json", changed("loot/loot.json", "tables[2]", "\"crate_inn.json\"")},
                                   {"loot/crate_inn.json", changed("loot/crate.json", "id", "\"crate_inn\"")},
                                   {"scenes/town.json", changed("scenes/town.json", "objects[0].data.table", "\"crate_inn\"")}});
    CHECK(Wrong(with) == Said{});
    CHECK(with.Lists().at("loot_tables") == Said{"kit", "crate", "crate_inn"});
    CHECK(Uses(with, "loot_tables", "crate_inn") == Said{"scenes/town.json#801 table"});
    CHECK(Uses(with, "loot_tables", "crate") == Said{});
    CHECK(Uses(with, "loot_tables", "kit").size() == 3);
    CHECK(all.Lists().at("loot_tables") == Said{"kit", "crate"});
    CHECK(Uses(all, "loot_tables", "crate").size() == 1);
    CHECK(with.Find("items", "nails", false)->content == all.Find("items", "nails", false)->content); // not read again

    // What another record says decides whether a field belongs: nails that no longer stack have no count.
    const Records single = all.With({{"items/nails/item.json", Of(R"({"version": 4, "id": "nails", "name": {"line": "n", "text": "釘"}, "slots": ["pack"]})")}});
    CHECK(Wrong(single) == Said{"loot/kit.json pools[1].entries[0].count check.not_here", "loot/crate.json pools[0].entries[0].count check.not_here",
                                "merchants/smith/merchant.json offers[0].items[1].count check.not_here"});
}

TEST_CASE("a file that is to go, and one that only the changed index names") {
    const Example example("records-with-files");
    const Records all = example.Read();
    CHECK(Wrong(all.With({{"loot/kit.json", nullptr}})) == Said{"loot/loot.json tables[0] records.not_there"});
    example.Write("loot/more.json", R"({"version": 1, "id": "more", "pools": [{"rolls": [1, 1], "entries": [{"weight": 1, "item": "pack"}]}]})");
    std::vector<SeenFile> sources;
    const Records with = all.With({{"loot/loot.json", Of(R"({"version": 1, "tables": ["kit.json", "crate.json", "more.json"]})")}}, &sources);
    CHECK(with.Lists().at("loot_tables") == Said{"kit", "crate", "more"});
    REQUIRE(sources.size() == 1); // the others are not read again
    CHECK(sources.front().path.ends_with("/content/loot/more.json"));
}

TEST_CASE("what is wrong with a file is said where it is, and the other files are read") {
    const Example example("records-wrong");
    SUBCASE("one that is not there is the index's") {
        fs::remove(example.root / "content/loot/kit.json");
        const Records all = example.Read();
        // Which table it was is not known, so nothing is said about those that refer to it.
        CHECK(Wrong(all) == Said{"loot/loot.json tables[0] records.not_there"});
        CHECK_FALSE(all.Lists().contains("loot_tables"));
        CHECK(all.Find("loot_tables", "crate", false) != nullptr);
    }
    SUBCASE("one that cannot be read is its own") {
        example.Write("weapons/nailer/weapon.json", "{");
        const Records all = example.Read();
        CHECK(Wrong(all) == Said{"weapons/nailer/weapon.json  records.unread"});
        CHECK(Title(all, "weapons", "nailer/weapon.json") == "ネイラー");
    }
    SUBCASE("an index that cannot be read says nothing about its records") {
        example.Write("items/items.json", "[]");
        const Records all = example.Read();
        CHECK(Wrong(all) == Said{"items/items.json  records.unread"});
        CHECK(all.Of("items") == nullptr);
    }
    SUBCASE("an index without its list") {
        example.Write("items/items.json", R"({"version": 1, "item": []})");
        CHECK(Wrong(example.Read()) == Said{"items/items.json items records.unread"});
    }
    SUBCASE("an index that is not there") {
        fs::remove(example.root / "content/merchants/merchants.json");
        CHECK(Wrong(example.Read()) == Said{"merchants/merchants.json  records.not_there"});
    }
    SUBCASE("names that are none, and one twice") {
        example.Write("loot/loot.json", R"({"version": 1, "tables": ["kit.json", 3, "../../out.json", "crate.json", "./kit.json"]})");
        const Records all = example.Read();
        CHECK(Wrong(all) == Said{"loot/loot.json tables[1] records.not_a_file", "loot/loot.json tables[2] records.not_a_file",
                                 "loot/loot.json tables[4] records.listed_twice"});
        CHECK(all.Of("loot_tables")->size() == 2);
        CHECK_FALSE(all.Lists().contains("loot_tables")); // one of those that are none may have been any
    }
    SUBCASE("an index of nothing: no reference to one is right") {
        example.Write("loot/loot.json", R"({"version": 1, "tables": []})");
        example.Write("items/items.json", R"({"version": 1, "items": []})");
        const Records all = example.Read();
        CHECK(all.Lists().at("items").empty());
        CHECK(std::ranges::count(Wrong(all), "merchants/smith/merchant.json offers[0].items[0].item check.reference") == 1);
    }
    SUBCASE("one with an id that is no JSON") {
        example.Write("loot/kit.json", "{");
        CHECK(Wrong(example.Read()) == Said{"loot/kit.json  records.unread"});
    }
    SUBCASE("two of one id: the later") {
        example.Change("loot/crate.json", "\"crate\"", "\"kit\"");
        const Records all = example.Read();
        CHECK(std::ranges::count(Wrong(all), "loot/crate.json id records.same_id") == 1);
        CHECK(std::ranges::count(Wrong(all), "loot/kit.json id records.same_id") == 0);
        CHECK(all.Find("loot_tables", "kit", false)->path == "loot/kit.json");
    }
    SUBCASE("one line with two texts: the later; with the same text it is one") {
        example.Change("items/nails/item.json", "item.nails.name", "item.nailer.name");
        CHECK(Wrong(example.Read()) == Said{"items/nails/item.json name.line records.same_line"});
        example.Change("items/nails/item.json", "釘", "ネイラー");
        CHECK(Wrong(example.Read()) == Said{});
        // Nor may two of one file, or of two kinds.
        example.Change("merchants/smith/merchant.json", "smith.no_room", "smith.greeting");
        example.Change("merchants/smith/merchant.json", "smith.greeting", "item.pack.name");
        CHECK(Wrong(example.Read()) == Said{"merchants/smith/merchant.json greeting.line records.same_line"});
        example.Change("merchants/smith/merchant.json", "item.pack.name", "smith.greeting");
        CHECK(Wrong(example.Read()) == Said{"merchants/smith/merchant.json no_room.line records.same_line"});
    }
    SUBCASE("what only looks like a line, and a line with no text, are not another text of one") {
        example.Change("weapons/nailer/weapon.json", "\"viewmodel/nailer.json\"", R"({"line": "item.nails.name", "text": "別"})");
        CHECK(Wrong(example.Read()) == Said{});
        example.Change("merchants/smith/merchant.json", "smith.greeting", "item.nails.name");
        example.Change("merchants/smith/merchant.json", "いらっしゃい。", "");
        const Said wrong = Wrong(example.Read());
        REQUIRE(wrong.size() == 1);
        CHECK(wrong.front().starts_with("merchants/smith/merchant.json greeting.text check."));
    }
    SUBCASE("a reference that is no text") {
        example.Change("merchants/smith/merchant.json", R"("item": "pack")", R"("item": 3)");
        const Records all = example.Read();
        CHECK(Wrong(all).size() == 1);
        CHECK(Uses(all, "items", "pack") == Said{"loot/crate.json pools[0].entries[2].item"});
    }
    SUBCASE("a value the description does not allow") {
        example.Change("loot/crate.json", "\"weight\": 5", "\"weight\": 0");
        CHECK(Wrong(example.Read()) == Said{"loot/crate.json pools[0].entries[2].weight check.min"});
    }
    SUBCASE("a scene: who uses what is not all known") {
        example.Write("scenes/town.json", "{}");
        const Records all = example.Read();
        CHECK(Wrong(all) == Said{"scenes/town.json  records.unread"});
        CHECK(all.Wrong().front().severity == Severity::Warning);
        fs::remove(example.root / "content/scenes/town.json");
        CHECK(Wrong(example.Read()) == Said{"scenes/town.json  records.not_there"});
    }
}

TEST_CASE("every file the records are made of is among the sources, also one that is not there yet") {
    const Example example("records-sources");
    example.Change("loot/loot.json", "\"crate.json\"", "\"crate.json\", \"soon.json\"");
    std::vector<SeenFile> sources;
    (void)Records::Read(std::make_shared<const Project>(Need(OpenProject(Utf8(example.root)))), &sources);
    const auto has = [&](const std::string& path) {
        return std::ranges::count_if(sources, [&](const SeenFile& seen) { return seen.path.ends_with("/content/" + path); });
    };
    for (const std::string path : {"loot/loot.json", "loot/kit.json", "loot/soon.json", "weapons/hands/weapon.json", "merchants/smith/merchant.json", "scenes/town.json"}) {
        CAPTURE(path);
        CHECK(has(path) == 1);
    }
}

#ifdef GYO_EDITOR_GAME_DESCRIPTION
TEST_CASE("the shipped data of the game reads, and the editor finds nothing wrong with it") {
    const auto folder = fs::path(GYO_EDITOR_GAME_DESCRIPTION).parent_path().parent_path();
    const auto project = std::make_shared<const Project>(Need(OpenProject(Utf8(folder))));
    const Records all = Records::Read(project);
    CHECK(Wrong(all) == Said{});
    // Also a kind this editor would leave out because it does not know how it is written.
    const auto written = Need(GYO::Engine::Json::Parse(ReadFile(GYO_EDITOR_GAME_DESCRIPTION)));
    const auto records = written.Root().AsObject()->Find("records");
    if (!records) return; // before the game says any
    for (const auto kind : *records->AsArray()) {
        const std::string name(*kind.AsObject()->Find("name")->AsString());
        CAPTURE(name);
        CHECK(project->description.FindRecord(name) != nullptr);
        CHECK(all.Of(name) != nullptr);
    }
}
#endif
