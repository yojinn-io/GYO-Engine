// The database: a content root's items opened together, edited a step at a time, checked against each other and the
// tables, and saved to the files that changed.

#include "TestSupport.hpp"

#include "item_editor/ItemDatabase.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace item_editor_tests {
namespace {

using namespace item_editor;

ItemDatabase Open(const std::filesystem::path& root) {
    auto database = ItemDatabase::Open(Utf8(root));
    REQUIRE_MESSAGE(database.has_value(), (database.has_value() ? "" : database.error().detail));
    return std::move(database).value();
}

bool Set(ItemDatabase& database, const std::string_view id, const std::string_view field, const std::string_view json) {
    const JsonValue value(json);
    const auto set = database.Set(id, field, value.Get());
    REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? "" : set.error().detail));
    return set.value();
}

std::map<std::string, std::string> ItemTexts(const std::filesystem::path& root) {
    std::map<std::string, std::string> texts;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root / "items")) {
        if (entry.is_regular_file()) texts[Utf8(std::filesystem::relative(entry.path(), root))] = ReadText(entry.path());
    }
    return texts;
}

bool HasProblem(const std::vector<Problem>& problems, const std::string_view item, const std::string_view field) {
    return std::any_of(problems.begin(), problems.end(),
                       [&](const Problem& problem) { return problem.item == item && problem.field == field; });
}

} // namespace

TEST_CASE("a content root opens with its items in the table's order and what they are checked against") {
    const ItemDatabase database = Open(kContent);
    REQUIRE(database.Items().size() == 5);
    CHECK(database.Items()[0].fields.id == "nailer_v2");
    CHECK(database.Items()[0].path == "nailer_v2/item.json");
    CHECK(database.Items()[4].fields.id == "pack_basic");
    CHECK(database.Failures().empty());
    CHECK(database.Weapons().size() == 3);
    CHECK(std::find(database.Weapons().begin(), database.Weapons().end(), "patchwood_ak/weapon.json") != database.Weapons().end());
    CHECK(std::vector<std::string>(database.CharacterKinds().begin(), database.CharacterKinds().end()) ==
          std::vector<std::string>{"primary", "secondary", "pocket", "backpack"});
    CHECK(database.Check().empty());
    CHECK_FALSE(database.Unsaved());
    CHECK(database.Find("rifle_ammo") != nullptr);
    CHECK(database.Find("nothing") == nullptr);
}

TEST_CASE("saving writes only the records that changed") {
    const auto root = CopyOfContent("save-changed");
    const auto before = ItemTexts(root);
    ItemDatabase database = Open(root);
    CHECK(Set(database, "rifle_ammo", "stack", "90"));
    CHECK(Set(database, "rifle_ammo", "name", R"j("ライフル弾 (箱)")j"));
    CHECK(database.Unsaved());

    const auto written = database.Save();
    REQUIRE(written.has_value());
    CHECK(written.value() == std::vector<std::string>{"items/rifle_ammo/item.json"});
    CHECK_FALSE(database.Unsaved());

    const auto after = ItemTexts(root);
    for (const auto& [path, text] : before) {
        if (path == "items/rifle_ammo/item.json") {
            CHECK(after.at(path) != text);
        } else {
            CHECK_MESSAGE(after.at(path) == text, path);
        }
    }
    const ItemDatabase reopened = Open(root);
    CHECK(reopened.Find("rifle_ammo")->fields.stack == 90U);
    CHECK(reopened.Find("rifle_ammo")->fields.name.text == "ライフル弾 (箱)");
    CHECK(reopened.Find("rifle_ammo")->fields == database.Find("rifle_ammo")->fields);

    // Nothing changed since: saving again writes nothing.
    const auto again = database.Save();
    REQUIRE(again.has_value());
    CHECK(again.value().empty());
}

TEST_CASE("each change is a step to undo and redo; setting what is there is no step") {
    ItemDatabase database = Open(kContent);
    CHECK_FALSE(database.CanUndo());
    CHECK_FALSE(Set(database, "nail_ammo", "stack", "60"));
    CHECK_FALSE(database.CanUndo());

    CHECK(Set(database, "nail_ammo", "stack", "30"));
    CHECK(Set(database, "nailer_v2", "look.color", "[1, 1, 1]"));
    CHECK(database.Undo());
    CHECK(database.Find("nailer_v2")->fields.color == Triple{0.35, 0.35, 0.4});
    CHECK(database.Find("nail_ammo")->fields.stack == 30U);
    CHECK(database.Undo());
    CHECK(database.Find("nail_ammo")->fields.stack == 60U);
    CHECK_FALSE(database.Unsaved());
    CHECK_FALSE(database.Undo());

    CHECK(database.Redo());
    CHECK(database.Find("nail_ammo")->fields.stack == 30U);
    CHECK(database.Unsaved());

    // A new step drops what was taken back.
    CHECK(Set(database, "nail_ammo", "stack", "20"));
    CHECK_FALSE(database.CanRedo());
    CHECK_FALSE(database.Redo());
}

TEST_CASE("undoing past a save leaves the records unsaved") {
    const auto root = CopyOfContent("undo-past-save");
    ItemDatabase database = Open(root);
    CHECK(Set(database, "nail_ammo", "stack", "30"));
    REQUIRE(database.Save().has_value());
    CHECK(database.Undo());
    CHECK(database.Unsaved());
    const auto written = database.Save();
    REQUIRE(written.has_value());
    CHECK(Open(root).Find("nail_ammo")->fields.stack == 60U);
}

TEST_CASE("an edit naming no item or no field, or a value the field does not take, changes nothing") {
    ItemDatabase database = Open(kContent);
    const JsonValue value("5");
    const auto noItem = database.Set("nothing", "stack", value.Get());
    REQUIRE_FALSE(noItem.has_value());
    CHECK(noItem.error().code == ErrorCode::UnknownItem);
    const auto noField = database.Set("nail_ammo", "id", value.Get());
    REQUIRE_FALSE(noField.has_value());
    CHECK(noField.error().code == ErrorCode::UnknownField);
    const JsonValue zero("0");
    const auto badValue = database.Set("nail_ammo", "stack", zero.Get());
    REQUIRE_FALSE(badValue.has_value());
    CHECK(badValue.error().code == ErrorCode::InvalidValue);
    CHECK_FALSE(database.CanUndo());
    CHECK_FALSE(database.Unsaved());
}

TEST_CASE("the rules between records and the tables") {
    SUBCASE("a weapon not in the weapon table") {
        ItemDatabase database = Open(kContent);
        Set(database, "nailer_v2", "weapon", R"("nailer_v3/weapon.json")");
        CHECK(HasProblem(database.Check(), "nailer_v2", "weapon"));
    }
    SUBCASE("a kind no slot takes") {
        ItemDatabase database = Open(kContent);
        Set(database, "nail_ammo", "slots", R"(["pocket", "belt"])");
        CHECK(HasProblem(database.Check(), "nail_ammo", "slots"));
        Set(database, "pack_basic", "container", R"([{"name": "belt_1", "kind": "belt"}])");
        CHECK_FALSE(HasProblem(database.Check(), "nail_ammo", "slots"));
    }
    SUBCASE("a kind only a container took, the container gone") {
        ItemDatabase database = Open(kContent);
        Set(database, "pack_basic", "container", "null");
        const auto problems = database.Check();
        CHECK(HasProblem(problems, "nail_ammo", "slots"));
        CHECK(HasProblem(problems, "nailer_v2", "slots"));
    }
    SUBCASE("a rule of one record") {
        ItemDatabase database = Open(kContent);
        Set(database, "rifle_ammo", "stack", "null");
        CHECK(HasProblem(database.Check(), "rifle_ammo", "stack"));
    }
    SUBCASE("two items of one id, and one line id with two texts") {
        const auto root = CopyOfContent("two-of-one");
        WriteText(root / "items" / "nail_ammo_copy" / "item.json",
                  R"({ "version": 4, "id": "nail_ammo", "name": { "line": "item.rifle_ammo.name", "text": "other" },)"
                  R"( "slots": ["pocket"], "ground": { "size": [1, 1, 1] } })");
        WriteText(root / "items" / "items.json",
                  R"({ "version": 1, "items": ["nail_ammo/item.json", "rifle_ammo/item.json", "nail_ammo_copy/item.json"] })");
        const ItemDatabase database = Open(root);
        const auto problems = database.Check();
        CHECK(HasProblem(problems, "nail_ammo", ""));
        CHECK(HasProblem(problems, "nail_ammo", "name"));
    }
}

TEST_CASE("saving is refused while a rule is broken, and writes nothing") {
    const auto root = CopyOfContent("save-refused");
    const auto before = ItemTexts(root);
    ItemDatabase database = Open(root);
    Set(database, "nail_ammo", "stack", "30");
    Set(database, "nailer_v2", "weapon", R"("nailer_v3/weapon.json")");
    const auto saved = database.Save();
    REQUIRE_FALSE(saved.has_value());
    CHECK(saved.error().code == ErrorCode::InvalidContent);
    CHECK(saved.error().detail.find("nailer_v2.weapon") != std::string::npos);
    CHECK(ItemTexts(root) == before);
    CHECK(database.Unsaved());
}

TEST_CASE("an item file that does not open is a failure; the others open") {
    const auto root = CopyOfContent("one-broken");
    WriteText(root / "items" / "nail_ammo" / "item.json", R"({ "version": 3 })");
    std::filesystem::remove(root / "items" / "rifle_ammo" / "item.json");
    const ItemDatabase database = Open(root);
    CHECK(database.Items().size() == 3);
    REQUIRE(database.Failures().size() == 2);
    CHECK(database.Failures()[0].path == "nail_ammo/item.json");
    CHECK(database.Failures()[0].error.code == ErrorCode::InvalidItem);
    CHECK(database.Failures()[1].path == "rifle_ammo/item.json");
    CHECK(database.Failures()[1].error.code == ErrorCode::ReadFailed);
}

TEST_CASE("a content root without the tables the game reads does not open") {
    const auto refused = [](const std::filesystem::path& root, const ErrorCode code) {
        const auto database = ItemDatabase::Open(Utf8(root));
        return !database.has_value() && database.error().code == code;
    };
    {
        const auto root = CopyOfContent("no-item-table");
        std::filesystem::remove(root / "items" / "items.json");
        CHECK(refused(root, ErrorCode::ReadFailed));
    }
    {
        const auto root = CopyOfContent("bad-item-table");
        WriteText(root / "items" / "items.json", R"({ "version": 2, "items": ["nail_ammo/item.json"] })");
        CHECK(refused(root, ErrorCode::InvalidTable));
        WriteText(root / "items" / "items.json", R"({ "version": 1, "items": [] })");
        CHECK(refused(root, ErrorCode::InvalidTable));
        WriteText(root / "items" / "items.json", R"({ "version": 1, "items": ["a/item.json", "a/item.json"] })");
        CHECK(refused(root, ErrorCode::InvalidTable));
    }
    {
        const auto root = CopyOfContent("bad-weapon-table");
        WriteText(root / "weapons" / "weapons.json", R"({ "version": 1 })");
        CHECK(refused(root, ErrorCode::InvalidTable));
    }
    {
        const auto root = CopyOfContent("bad-character");
        WriteText(root / "characters" / "player" / "character.json", R"({ "equipment_slots": [{ "name": "a" }] })");
        CHECK(refused(root, ErrorCode::InvalidTable));
    }
}

} // namespace item_editor_tests

namespace item_editor_tests {
namespace {

using namespace item_editor;

std::vector<std::string> SlotsOf(const ItemDatabase& database, const std::string_view id) {
    return database.Find(id)->fields.slots;
}

} // namespace

TEST_CASE("a list field changes by one element: insert, remove, move, each a step") {
    ItemDatabase database = Open(kContent);
    const JsonValue belt(R"("backpack")");
    const auto inserted = database.InsertElement("nail_ammo", "slots", 1, belt.Get());
    REQUIRE(inserted.has_value());
    CHECK(SlotsOf(database, "nail_ammo") == std::vector<std::string>{"pocket", "backpack", "pack"});
    const auto atEnd = database.InsertElement("nail_ammo", "slots", 3, belt.Get());
    REQUIRE(atEnd.has_value());
    CHECK(SlotsOf(database, "nail_ammo") == std::vector<std::string>{"pocket", "backpack", "pack", "backpack"});
    REQUIRE(database.RemoveElement("nail_ammo", "slots", 3).has_value());
    REQUIRE(database.MoveElement("nail_ammo", "slots", 0, 2).has_value());
    CHECK(SlotsOf(database, "nail_ammo") == std::vector<std::string>{"backpack", "pack", "pocket"});

    CHECK(database.Undo());
    CHECK(database.Undo());
    CHECK(database.Undo());
    CHECK(SlotsOf(database, "nail_ammo") == std::vector<std::string>{"pocket", "backpack", "pack"});
    CHECK(database.Undo());
    CHECK_FALSE(database.Unsaved());

    // A container's slot, and a container where there was none.
    const JsonValue slot(R"({"name": "pack_7", "kind": "pack"})");
    REQUIRE(database.InsertElement("pack_basic", "container", 6, slot.Get()).has_value());
    CHECK(database.Find("pack_basic")->fields.container.back() == ContainerSlot{"pack_7", "pack"});
    REQUIRE(database.InsertElement("nailer_v2", "container", 0, slot.Get()).has_value());
    CHECK(database.Find("nailer_v2")->fields.container.size() == 1);
}

TEST_CASE("a list change the field does not take changes nothing") {
    ItemDatabase database = Open(kContent);
    const auto code = [](const Result<bool>& result) { return result.has_value() ? ErrorCode{} : result.error().code; };
    const JsonValue kind(R"("pocket")");
    CHECK(code(database.InsertElement("nail_ammo", "slots", 3, kind.Get())) == ErrorCode::InvalidValue);
    CHECK(code(database.InsertElement("nail_ammo", "stack", 0, kind.Get())) == ErrorCode::InvalidValue);
    CHECK(code(database.InsertElement("nail_ammo", "id", 0, kind.Get())) == ErrorCode::UnknownField);
    CHECK(code(database.InsertElement("nothing", "slots", 0, kind.Get())) == ErrorCode::UnknownItem);
    const JsonValue number("3");
    CHECK(code(database.InsertElement("nail_ammo", "slots", 0, number.Get())) == ErrorCode::InvalidValue);
    const JsonValue sameName(R"({"name": "pack_1", "kind": "pack"})");
    CHECK(code(database.InsertElement("pack_basic", "container", 0, sameName.Get())) == ErrorCode::InvalidValue);
    CHECK(code(database.RemoveElement("nail_ammo", "slots", 2)) == ErrorCode::InvalidValue);
    CHECK(code(database.MoveElement("nail_ammo", "slots", 0, 2)) == ErrorCode::InvalidValue);
    REQUIRE(database.RemoveElement("rifle_ammo", "slots", 0).has_value());
    CHECK(code(database.RemoveElement("rifle_ammo", "slots", 0)) == ErrorCode::InvalidValue); // the last kind
    CHECK(SlotsOf(database, "rifle_ammo") == std::vector<std::string>{"pack"});
    CHECK(SlotsOf(database, "nail_ammo") == std::vector<std::string>{"pocket", "pack"});
}

} // namespace item_editor_tests

namespace item_editor_tests {
namespace {

using namespace item_editor;

std::vector<std::string> TableOf(const std::filesystem::path& root) {
    const std::string text = ReadText(root / "items" / "items.json");
    const auto document = GYO::Engine::Json::Parse(text);
    REQUIRE(document.has_value());
    std::vector<std::string> paths;
    for (const auto entry : document->Root().AsObject()->Find("items")->AsArray().value()) paths.emplace_back(entry.AsString().value());
    return paths;
}

} // namespace

TEST_CASE("a record is added at the end of the table, a copy of another or a plain one, and saved to its own file") {
    const auto root = CopyOfContent("add");
    ItemDatabase database = Open(root);
    REQUIRE(database.AddItem("bolt_ammo", "nail_ammo").has_value());
    REQUIRE(database.AddItem("rock").has_value());
    const ItemEntry* bolt = database.Find("bolt_ammo");
    REQUIRE(bolt != nullptr);
    CHECK(bolt->path == "bolt_ammo/item.json");
    CHECK(bolt->fields.name == Line{"item.bolt_ammo.name", "釘"});
    CHECK(bolt->fields.stack == 60U);
    const ItemEntry* rock = database.Find("rock");
    CHECK(rock->fields.name == Line{"item.rock.name", "rock"});
    CHECK(rock->fields.slots == std::vector<std::string>{"primary"});
    CHECK(rock->fields.groundSize == Triple{0.2, 0.2, 0.2});
    CHECK(database.Items().back().fields.id == "rock");
    CHECK(database.Check().empty());

    const auto written = database.Save();
    REQUIRE(written.has_value());
    CHECK(written.value() == std::vector<std::string>{"items/bolt_ammo/item.json", "items/rock/item.json", "items/items.json"});
    CHECK(TableOf(root).size() == 7);
    CHECK(TableOf(root).back() == "rock/item.json");
    CHECK(ReadText(root / "items" / "rock" / "item.json") ==
          "{\n"
          "  \"version\": 4,\n"
          "  \"id\": \"rock\",\n"
          "  \"name\": {\"line\":\"item.rock.name\",\"text\":\"rock\"},\n"
          "  \"slots\": [\"primary\"],\n"
          "  \"ground\": {\"size\":[0.2,0.2,0.2]}\n"
          "}\n");
    const ItemDatabase reopened = Open(root);
    CHECK(reopened.Find("bolt_ammo")->fields == database.Find("bolt_ammo")->fields);
    CHECK_FALSE(database.Unsaved());
}

TEST_CASE("a copied description gets the new id's line id") {
    const auto root = CopyOfContent("add-description");
    ItemDatabase database = Open(root);
    Set(database, "nail_ammo", "description", R"("Nails.")");
    REQUIRE(database.AddItem("bolt_ammo", "nail_ammo").has_value());
    CHECK(database.Find("bolt_ammo")->fields.description == Line{"item.bolt_ammo.description", "Nails."});
    CHECK(database.Check().empty());
}

TEST_CASE("an id that cannot be added changes nothing") {
    const auto root = CopyOfContent("add-refused");
    WriteText(root / "items" / "stray" / "item.json", "{}");
    ItemDatabase database = Open(root);
    const auto code = [&](const std::string_view id, const std::optional<std::string_view> from = std::nullopt) {
        const auto added = database.AddItem(id, from);
        return added.has_value() ? ErrorCode{} : added.error().code;
    };
    CHECK(code("") == ErrorCode::InvalidValue);
    CHECK(code(std::string(65, 'i')) == ErrorCode::InvalidValue);
    CHECK(code("a/b") == ErrorCode::InvalidValue);
    CHECK(code("a\\b") == ErrorCode::InvalidValue);
    CHECK(code("c:") == ErrorCode::InvalidValue);
    CHECK(code("..") == ErrorCode::InvalidValue);
    CHECK(code("nail_ammo") == ErrorCode::InvalidValue);
    CHECK(code("stray") == ErrorCode::InvalidValue);
    CHECK(code("fresh", "nothing") == ErrorCode::UnknownItem);
    CHECK(code(std::string(64, 'i')) == ErrorCode{});
    REQUIRE(database.Undo());
    CHECK_FALSE(database.CanUndo());
    CHECK(database.Items().size() == 5);
}

TEST_CASE("a removed record leaves the table, and its file goes when saving") {
    const auto root = CopyOfContent("remove");
    ItemDatabase database = Open(root);
    REQUIRE(database.RemoveItem("rifle_ammo").has_value());
    CHECK(database.Find("rifle_ammo") == nullptr);
    CHECK(database.Unsaved());
    CHECK(std::filesystem::exists(root / "items" / "rifle_ammo" / "item.json"));
    const auto noItem = database.RemoveItem("rifle_ammo");
    REQUIRE_FALSE(noItem.has_value());
    CHECK(noItem.error().code == ErrorCode::UnknownItem);

    const auto written = database.Save();
    REQUIRE(written.has_value());
    CHECK(written.value() == std::vector<std::string>{"items/items.json", "items/rifle_ammo/item.json"});
    CHECK_FALSE(std::filesystem::exists(root / "items" / "rifle_ammo" / "item.json"));
    CHECK(TableOf(root) == std::vector<std::string>{"nailer_v2/item.json", "nail_ammo/item.json", "patchwood_ak/item.json",
                                                    "pack_basic/item.json"});
    CHECK(Open(root).Items().size() == 4);

    // Undone and saved, it comes back where it was.
    CHECK(database.Undo());
    REQUIRE(database.Save().has_value());
    CHECK(TableOf(root).at(3) == "rifle_ammo/item.json");
    CHECK(Open(root).Find("rifle_ammo")->fields == ReadItem(ReadText(kContent / "items" / "rifle_ammo" / "item.json"))->fields);
}

TEST_CASE("removing the container that gave a kind its slot is a problem saving finds") {
    ItemDatabase database = Open(kContent);
    REQUIRE(database.RemoveItem("pack_basic").has_value());
    CHECK(HasProblem(database.Check(), "nail_ammo", "slots"));
}

TEST_CASE("an entry that did not open stays in the table when it is written") {
    const auto root = CopyOfContent("keep-failure");
    WriteText(root / "items" / "nail_ammo" / "item.json", R"({ "version": 3 })");
    ItemDatabase database = Open(root);
    REQUIRE(database.RemoveItem("rifle_ammo").has_value());
    REQUIRE(database.Save().has_value());
    CHECK(TableOf(root) == std::vector<std::string>{"nailer_v2/item.json", "nail_ammo/item.json", "patchwood_ak/item.json",
                                                    "pack_basic/item.json"});
    CHECK(ReadText(root / "items" / "nail_ammo" / "item.json") == R"({ "version": 3 })");
}

} // namespace item_editor_tests
