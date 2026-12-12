// The editor's knowledge of item.json against the game's reading of it (object_fps_pvp's sim::ParseItem, ParseItemLook,
// ParseItemList, LineWithTwoTexts): what the editor writes, the game reads as the editor's fields; what the editor
// refuses, the game refuses; what the editor takes, the game takes. Built only with the game in the build.

#include "TestSupport.hpp"

#include "item_editor/ItemDatabase.hpp"
#include "item_editor/ItemRecord.hpp"

#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace item_editor_tests {
namespace {

using namespace item_editor;
namespace Sim = object_fps_pvp::sim;

const std::array<std::string, 5> kShipped{"nailer_v2", "nail_ammo", "patchwood_ak", "rifle_ammo", "pack_basic"};

struct GameReading final {
    std::optional<Sim::ItemDefinition> definition;
    std::optional<Sim::ItemLook> look;
    std::string error;
    [[nodiscard]] bool Takes() const { return definition && look; }
};

GameReading GameRead(const std::string_view text) {
    GameReading reading;
    reading.definition = Sim::ParseItem(text, reading.error);
    if (!reading.definition) return reading;
    reading.look = Sim::ParseItemLook(text, reading.error);
    return reading;
}

// Whether the editor takes the file: it reads, and its fields break no rule between them.
bool EditorTakes(const std::string_view text) {
    const auto file = ReadItem(text);
    return file.has_value() && CheckRecord(file->fields).empty();
}

// What the game read is the editor's fields (its numbers in single precision).
void CheckSameRecord(const ItemFields& fields, const GameReading& game) {
    REQUIRE_MESSAGE(game.Takes(), game.error);
    const Sim::ItemDefinition& definition = *game.definition;
    CHECK(definition.id == fields.id);
    CHECK(definition.name == Sim::ItemLine{fields.name.line, fields.name.text});
    CHECK(definition.description.has_value() == fields.description.has_value());
    if (definition.description && fields.description) {
        CHECK(*definition.description == Sim::ItemLine{fields.description->line, fields.description->text});
    }
    CHECK(definition.slots == fields.slots);
    CHECK(definition.weaponPath == fields.weapon);
    CHECK(definition.stack.has_value() == fields.stack.has_value());
    if (definition.stack && fields.stack) CHECK(std::uint64_t{*definition.stack} == *fields.stack);
    CHECK(definition.ammoCaliber == fields.caliber);
    REQUIRE(definition.container.size() == fields.container.size());
    for (std::size_t index = 0; index < fields.container.size(); ++index) {
        CHECK(definition.container[index] == Sim::EquipmentSlot{fields.container[index].name, fields.container[index].kind});
    }
    CHECK(definition.ground.size.x == static_cast<float>(fields.groundSize[0]));
    CHECK(definition.ground.size.y == static_cast<float>(fields.groundSize[1]));
    CHECK(definition.ground.size.z == static_cast<float>(fields.groundSize[2]));
    CHECK(game.look->id == fields.id);
    if (fields.color) {
        CHECK(game.look->color.x == static_cast<float>((*fields.color)[0]));
        CHECK(game.look->color.y == static_cast<float>((*fields.color)[1]));
        CHECK(game.look->color.z == static_cast<float>((*fields.color)[2]));
    } else {
        CHECK(game.look->color.x == Sim::ItemLook{}.color.x);
    }
}

std::string Written(const ItemFields& fields, const ItemFile& read) {
    auto text = WriteItem(fields, read);
    REQUIRE(text.has_value());
    return std::move(text).value();
}

void Set(ItemFields& fields, const Field field, const std::string_view json) {
    const JsonValue value(json);
    const auto set = SetField(fields, field, value.Get());
    REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? "" : set.error().detail));
}

// A record with member at key replaced (or added) by value, as JSON text: the members of a valid record otherwise.
std::string RecordWith(const std::string_view key, const std::string_view value) {
    const std::vector<std::pair<std::string, std::string>> base{
        {"version", "4"},
        {"id", R"("box")"},
        {"name", R"({ "line": "item.box.name", "text": "Box" })"},
        {"slots", R"(["pocket"])"},
        {"ground", R"({ "size": [0.5, 0.5, 0.5] })"},
    };
    std::string text = "{";
    bool replaced = false;
    for (const auto& [member, json] : base) {
        if (member == key && value.empty()) {
            replaced = true;
            continue; // left out
        }
        text += (text.size() > 1 ? ", \"" : " \"") + member + "\": " + (member == key ? std::string(value) : json);
        replaced = replaced || member == key;
    }
    if (!replaced) text += ", \"" + std::string(key) + "\": " + std::string(value);
    return text + " }";
}

} // namespace

TEST_CASE("each shipped record, written by the editor, is what the game read from its file") {
    for (const std::string& id : kShipped) {
        CAPTURE(id);
        const std::string original = ReadText(kContent / "items" / id / "item.json");
        const auto file = ReadItem(original);
        REQUIRE(file.has_value());
        const GameReading before = GameRead(original);
        CheckSameRecord(file->fields, before);
        const GameReading after = GameRead(Written(file->fields, file.value()));
        REQUIRE(after.Takes());
        CHECK(*after.definition == *before.definition);
        CHECK(*after.look == *before.look);
    }
}

TEST_CASE("each field changed by the editor reads in the game as the editor's value, the others as before") {
    struct Change final {
        Field field;
        std::string value;
    };
    const std::vector<Change> changes{
        {Field::Name, R"("釘弾 ／ 長い名前")"},
        {Field::Description, R"("説明の文")"},
        {Field::Slots, R"(["pocket", "backpack", "pack"])"},
        {Field::GroundSize, "[0.25, 1e-3, 3.5]"},
        {Field::Color, "[0, 1, 0.123456789]"},
        {Field::Container, R"([{"name": "inner", "kind": "pocket"}])"},
        {Field::Stack, "4294967295"},
        {Field::Caliber, R"("bolt")"},
        {Field::Weapon, R"("fists/weapon.json")"},
    };
    for (const std::string& id : kShipped) {
        const auto file = ReadItem(ReadText(kContent / "items" / id / "item.json"));
        REQUIRE(file.has_value());
        for (const Change& change : changes) {
            CAPTURE(id);
            CAPTURE(change.value);
            ItemFields fields = file->fields;
            Set(fields, change.field, change.value);
            // Only what keeps the record's own rules: the game refuses the others (the next test).
            if (!CheckRecord(fields).empty()) continue;
            CheckSameRecord(fields, GameRead(Written(fields, file.value())));
        }
        ItemFields removed = file->fields;
        for (const Field field : {Field::Description, Field::Color, Field::Container, Field::Weapon, Field::Caliber}) {
            Set(removed, field, "null");
        }
        if (removed.caliber || !CheckRecord(removed).empty()) continue;
        CheckSameRecord(removed, GameRead(Written(removed, file.value())));
    }
}

TEST_CASE("a record the editor refuses, the game refuses; one it takes, the game takes") {
    const std::vector<std::pair<std::string, std::string>> cases{
        // the record itself
        {"version", ""}, {"version", "3"}, {"version", "5"}, {"id", ""}, {"id", R"("")"},
        {"id", "\"" + std::string(64, 'i') + "\""}, {"id", "\"" + std::string(65, 'i') + "\""},
        {"price", "3"},
        // name, description
        {"name", ""}, {"name", R"("Box")"}, {"name", R"({ "line": "n", "text": "" })"},
        {"name", R"({ "line": "", "text": "Box" })"}, {"name", R"({ "text": "Box" })"},
        {"name", R"({ "line": "n", "text": "Box", "more": 1 })"},
        {"name", R"({ "line": "n", "text": ")" + std::string(128, 'a') + R"(" })"},
        {"name", R"({ "line": "n", "text": ")" + std::string(129, 'a') + R"(" })"},
        {"name", R"({ "line": ")" + std::string(64, 'l') + R"(", "text": "Box" })"},
        {"name", R"({ "line": ")" + std::string(65, 'l') + R"(", "text": "Box" })"},
        {"description", R"({ "line": "d", "text": ")" + std::string(1024, 'a') + R"(" })"},
        {"description", R"({ "line": "d", "text": ")" + std::string(1025, 'a') + R"(" })"},
        {"description", R"({ "line": "d" })"},
        // slots
        {"slots", ""}, {"slots", "[]"}, {"slots", R"("pocket")"}, {"slots", R"(["pocket", "pocket"])"},
        {"slots", R"([""])"}, {"slots", "[\"" + std::string(32, 'k') + "\"]"}, {"slots", "[\"" + std::string(33, 'k') + "\"]"},
        {"slots", "[3]"},
        // weapon
        {"weapon", R"("w/weapon.json")"}, {"weapon", R"("../weapon.json")"}, {"weapon", R"("./weapon.json")"},
        {"weapon", R"("a//b.json")"}, {"weapon", R"("/a.json")"}, {"weapon", R"("a\\b.json")"}, {"weapon", R"("c:a.json")"},
        {"weapon", R"("")"}, {"weapon", "1"},
        // stack
        {"stack", "1"}, {"stack", "0"}, {"stack", "4294967295"}, {"stack", "4294967296"}, {"stack", "1.5"}, {"stack", "-1"},
        {"stack", R"("3")"},
        // ammo (no stack: the rule between fields)
        {"ammo", R"({ "caliber": "c" })"}, {"ammo", R"({})"}, {"ammo", R"({ "caliber": "" })"}, {"ammo", R"("c")"},
        // container
        {"container", R"([{ "name": "a", "kind": "k" }])"}, {"container", "[]"},
        {"container", R"([{ "name": "a", "kind": "k" }, { "name": "a", "kind": "j" }])"},
        {"container", R"([{ "name": "a" }])"}, {"container", R"([{ "name": "a", "kind": "k", "more": 1 }])"},
        {"container", R"([{ "name": "", "kind": "k" }])"}, {"container", "[{ \"name\": \"" + std::string(33, 'n') + "\", \"kind\": \"k\" }]"},
        // ground
        {"ground", ""}, {"ground", R"({ "size": [1, 1, 1] })"}, {"ground", R"({ "size": [0, 1, 1] })"},
        {"ground", R"({ "size": [-1, 1, 1] })"}, {"ground", R"({ "size": [1, 1] })"}, {"ground", R"({ "size": [1e-50, 1, 1] })"},
        {"ground", R"({ "size": [1e39, 1, 1] })"}, {"ground", R"({ "size": [1, 1, 1], "more": 1 })"}, {"ground", R"({})"},
        // look
        {"look", R"({})"}, {"look", R"({ "color": [0, 1, 0.5] })"}, {"look", R"({ "color": [0, 1.0001, 0.5] })"},
        {"look", R"({ "color": [-0.0001, 1, 0.5] })"}, {"look", R"({ "color": [1, 1] })"}, {"look", R"({ "colour": [1, 1, 1] })"},
        {"look", R"([1, 1, 1])"},
    };
    std::size_t taken = 0;
    for (const auto& [key, value] : cases) {
        const std::string text = RecordWith(key, value);
        CAPTURE(text);
        const GameReading game = GameRead(text);
        CAPTURE(game.error);
        CHECK(EditorTakes(text) == game.Takes());
        taken += game.Takes() ? 1 : 0;
    }
    // Both sides of the limits are among the cases.
    CHECK(taken == 13);
    CHECK(cases.size() - taken == 59);
}

TEST_CASE("the rules between the fields: the editor's and the game's agree") {
    const std::vector<std::string> extras{
        R"(, "stack": 3, "ammo": { "caliber": "c" })",
        R"(, "ammo": { "caliber": "c" })",
        R"(, "weapon": "w.json")",
        R"(, "weapon": "w.json", "stack": 3)",
        R"(, "container": [{ "name": "a", "kind": "k" }])",
        R"(, "container": [{ "name": "a", "kind": "k" }], "stack": 3)",
        R"(, "weapon": "w.json", "ammo": { "caliber": "c" }, "stack": 3)",
    };
    std::size_t taken = 0;
    for (const std::string& extra : extras) {
        const std::string text = R"({ "version": 4, "id": "box", "name": { "line": "n", "text": "Box" }, "slots": ["pocket"],)"
                                 R"( "ground": { "size": [1, 1, 1] })" + extra + " }";
        CAPTURE(text);
        const GameReading game = GameRead(text);
        CAPTURE(game.error);
        CHECK(EditorTakes(text) == game.Takes());
        taken += game.Takes() ? 1 : 0;
    }
    CHECK(taken == 3); // stack with ammo, a weapon alone, a container alone
}

TEST_CASE("a line id of two texts: the editor and the game find it alike") {
    for (const bool sameText : {true, false}) {
        CAPTURE(sameText);
        const auto root = CopyOfContent(sameText ? "line-same" : "line-other");
        // A second record whose name has rifle_ammo's name line, with its text or another.
        const std::string copy = R"({ "version": 4, "id": "copy", "name": { "line": "item.rifle_ammo.name", "text": )" +
                                 std::string(sameText ? R"("ライフル弾")" : R"("別の文")") +
                                 R"( }, "slots": ["pocket"], "ground": { "size": [1, 1, 1] } })";
        WriteText(root / "items" / "copy" / "item.json", copy);
        WriteText(root / "items" / "items.json", R"({ "version": 1, "items": ["rifle_ammo/item.json", "copy/item.json"] })");

        const auto database = ItemDatabase::Open(Utf8(root));
        REQUIRE(database.has_value());
        const auto problems = database->Check();
        const bool editorFinds = std::any_of(problems.begin(), problems.end(), [](const Problem& p) { return p.field == "name"; });

        const std::vector<Sim::ItemDefinition> items{*GameRead(ReadText(root / "items" / "rifle_ammo" / "item.json")).definition,
                                                     *GameRead(copy).definition};
        const bool gameFinds = Sim::LineWithTwoTexts(items).has_value();
        CHECK(editorFinds == gameFinds);
        CHECK(gameFinds == !sameText);
    }
}

TEST_CASE("the table the editor writes is one the game reads, in the editor's order") {
    const auto root = CopyOfContent("table");
    auto opened = ItemDatabase::Open(Utf8(root));
    REQUIRE(opened.has_value());
    ItemDatabase database = std::move(opened).value();
    REQUIRE(database.AddItem("rock").has_value());
    REQUIRE(database.RemoveItem("nail_ammo").has_value());
    REQUIRE(database.Save().has_value());
    std::string error;
    const auto paths = Sim::ParseItemList(ReadText(root / "items" / "items.json"), error);
    REQUIRE_MESSAGE(paths.has_value(), error);
    CHECK(*paths == std::vector<std::string>{"nailer_v2/item.json", "patchwood_ak/item.json", "rifle_ammo/item.json",
                                             "pack_basic/item.json", "rock/item.json"});
    for (const std::string& path : *paths) {
        CAPTURE(path);
        const std::string text = ReadText(root / "items" / path);
        const auto file = ReadItem(text);
        REQUIRE(file.has_value());
        CheckSameRecord(file->fields, GameRead(text));
    }
}

} // namespace item_editor_tests
