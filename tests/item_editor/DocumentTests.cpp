// The document gyo.item_db: its records' fields and the values they take, reading and writing its text, and what a
// document must keep on its own.

#include "TestSupport.hpp"

#include "item_editor/ItemDocument.hpp"
#include "item_editor/ItemRecord.hpp"

#include <string>
#include <vector>

namespace item_editor_tests {
namespace {

using namespace item_editor;

std::vector<ItemFields> Parse(const std::string_view text) {
    auto items = ParseItemDocument(text);
    REQUIRE_MESSAGE(items.has_value(), (items.has_value() ? "" : items.error().detail));
    return std::move(items).value();
}

std::string Text(const std::vector<ItemFields>& items) {
    auto text = ItemDocumentText(items);
    REQUIRE_MESSAGE(text.has_value(), (text.has_value() ? "" : text.error().detail));
    return std::move(text).value();
}

// A document of one record whose members are written in record.
std::string OneRecord(const std::string_view record) {
    return R"j({"schema": "gyo.item_db", "version": 1, "items": [)j" + std::string(record) + "]}";
}

constexpr std::string_view kPlain = R"j({"id": "rock", "name": "Rock", "slots": [], "ground_size": [0.2, 0.2, 0.2]})j";

// The record kPlain with member added before its closing brace.
std::string PlainWith(const std::string_view member) {
    std::string record(kPlain);
    record.insert(record.size() - 1, ", " + std::string(member));
    return OneRecord(record);
}

void Refused(const std::string& text, const ErrorCode code, const std::string_view where) {
    CAPTURE(text);
    const auto items = ParseItemDocument(text);
    REQUIRE_FALSE(items.has_value());
    CHECK(items.error().code == code);
    CHECK_MESSAGE(items.error().detail.find(where) != std::string::npos, items.error().detail);
}

} // namespace

TEST_CASE("the shipped items as a document read as their records and write back byte for byte") {
    const std::string text = ShippedText();
    const std::vector<ItemFields> items = Parse(text);
    REQUIRE(items.size() == 5);
    CHECK(items[0].id == "nailer_v2");
    CHECK(items[0].name == "ネイラー");
    CHECK(items[0].weapon == "../weapons/nailer_v2/weapon.json");
    CHECK_FALSE(items[0].stack.has_value());
    CHECK(items[1].stack == 60U);
    CHECK(items[1].caliber == "nail");
    CHECK(items[1].groundSize == Triple{0.2, 0.12, 0.15});
    CHECK(items[1].color == Triple{0.75, 0.6, 0.2});
    REQUIRE(items[4].container.has_value());
    CHECK(items[4].container->size() == 6);
    CHECK(items[4].container->front() == ContainerSlot{"pack_1", "pack"});
    CHECK_FALSE(items[4].description.has_value());
    CHECK(Text(items) == text);
}

TEST_CASE("each field set writes a document that reads back with that value and the rest unchanged") {
    const std::vector<ItemFields> shipped = Parse(ShippedText());
    const std::vector<std::pair<std::string_view, std::string_view>> edits{
        {"name", R"j("釘弾")j"},
        {"description", R"j("A box of nails.")j"},
        {"slots", R"j(["pocket"])j"},
        {"weapon", R"j("../weapons/nailer_v3/weapon.json")j"},
        {"stack", "90"},
        {"caliber", R"j("rivet")j"},
        {"container", R"j([{"name": "inner", "kind": "pocket"}])j"},
        {"ground_size", "[0.25, 0.125, 1.0]"},
        {"color", "[0.0, 1.0, 0.5]"},
    };
    for (const auto& [name, json] : edits) {
        CAPTURE(name);
        std::vector<ItemFields> items = shipped;
        const FieldInfo* info = FindField(name);
        REQUIRE(info != nullptr);
        const JsonValue value(json);
        REQUIRE(SetField(items[1], info->field, value.Get()).has_value());
        CHECK(FieldText(items[1], info->field) == FieldText(Parse(Text(items))[1], info->field));
        const std::vector<ItemFields> read = Parse(Text(items));
        CHECK(read == items);
        CHECK(read[1] != shipped[1]);
        for (std::size_t other = 0; other < read.size(); ++other) {
            if (other != 1) CHECK(read[other] == shipped[other]);
        }
    }
}

TEST_CASE("an optional field set to null is left out of the text, and an empty container stays one") {
    std::vector<ItemFields> items = Parse(ShippedText());
    for (const std::string_view name : {"weapon", "color"}) {
        REQUIRE(SetField(items[0], FindField(name)->field, JsonValue("null").Get()).has_value());
    }
    REQUIRE(SetField(items[4], Field::Container, JsonValue("[]").Get()).has_value());
    const std::string text = Text(items);
    const std::vector<ItemFields> read = Parse(text);
    CHECK_FALSE(read[0].weapon.has_value());
    CHECK_FALSE(read[0].color.has_value());
    REQUIRE(read[4].container.has_value());
    CHECK(read[4].container->empty());
    CHECK(read == items);
}

TEST_CASE("a value the field does not take is refused and the record is unchanged") {
    ItemFields fields = Parse(ShippedText())[1];
    const ItemFields before = fields;
    const std::vector<std::pair<std::string_view, std::string_view>> refused{
        {"name", "7"},
        {"name", "null"},
        {"description", "[]"},
        {"slots", R"j("pocket")j"},
        {"slots", R"j(["pocket", 1])j"},
        {"weapon", R"j("")j"},
        {"weapon", "3"},
        {"stack", "-1"},
        {"stack", "1.5"},
        {"stack", R"j("60")j"},
        {"caliber", "{}"},
        {"container", R"j([{"name": "a"}])j"},
        {"container", R"j([{"name": "a", "kind": "b", "size": 2}])j"},
        {"container", R"j([{"name": "a", "kind": 2}])j"},
        {"container", R"j(["a"])j"},
        {"ground_size", "[1, 2]"},
        {"ground_size", "[1, 2, 3, 4]"},
        {"ground_size", R"j([1, 2, "3"])j"},
        {"ground_size", "null"},
        {"color", "[0, 0, 1.01]"},
        {"color", "[-0.01, 0, 0]"},
        {"color", "[0, 0]"},
    };
    for (const auto& [name, json] : refused) {
        CAPTURE(name);
        CAPTURE(json);
        const auto set = SetField(fields, FindField(name)->field, JsonValue(json).Get());
        REQUIRE_FALSE(set.has_value());
        CHECK(set.error().code == ErrorCode::InvalidValue);
        CHECK(set.error().detail == name);
        CHECK(fields == before);
    }
}

TEST_CASE("values a game refuses but the document holds are taken: the game's rules are not the editor's") {
    // An empty name and slots, a stack of 0, ammunition without a stack beside a weapon, a box of no size: making the
    // game's data refuses them, the document keeps them.
    const std::vector<ItemFields> items = Parse(OneRecord(
        R"j({"id": "odd", "name": "", "slots": [], "weapon": "w.json", "stack": 0, "caliber": "nail",
            "container": [{"name": "a", "kind": "x"}, {"name": "a", "kind": "x"}], "ground_size": [0, -1, 0]})j"));
    REQUIRE(items.size() == 1);
    CHECK(items[0].stack == 0U);
    CHECK(items[0].groundSize == Triple{0.0, -1.0, 0.0});
    CHECK(Parse(Text(items)) == items);
    CHECK(Parse(R"j({"schema": "gyo.item_db", "version": 1, "items": []})j").empty());
}

TEST_CASE("a document is refused for what it must keep on its own, naming where") {
    Refused("{", ErrorCode::InvalidDocument, "");
    Refused("[]", ErrorCode::InvalidDocument, "the document");
    Refused(R"j({"schema": "gyo.model_events", "version": 1, "items": []})j", ErrorCode::InvalidDocument, "schema");
    Refused(R"j({"version": 1, "items": []})j", ErrorCode::InvalidDocument, "schema");
    Refused(R"j({"schema": "gyo.item_db", "version": 2, "items": []})j", ErrorCode::InvalidDocument, "version");
    Refused(R"j({"schema": "gyo.item_db", "items": []})j", ErrorCode::InvalidDocument, "version");
    Refused(R"j({"schema": "gyo.item_db", "version": 1})j", ErrorCode::InvalidDocument, "items");
    Refused(R"j({"schema": "gyo.item_db", "version": 1, "items": {}})j", ErrorCode::InvalidDocument, "items");
    Refused(R"j({"schema": "gyo.item_db", "version": 1, "items": [], "notes": ""})j", ErrorCode::InvalidDocument, "notes");
    Refused(OneRecord("3"), ErrorCode::InvalidDocument, "items[0]");
    Refused(PlainWith(R"j("weight": 2)j"), ErrorCode::InvalidDocument, "items[0].weight");
    Refused(PlainWith(R"j("color": [2, 0, 0])j"), ErrorCode::InvalidDocument, "items[0].color");
    Refused(OneRecord(R"j({"name": "Rock", "slots": [], "ground_size": [1, 1, 1]})j"), ErrorCode::InvalidDocument, "items[0].id");
    Refused(OneRecord(R"j({"id": "", "name": "Rock", "slots": [], "ground_size": [1, 1, 1]})j"), ErrorCode::InvalidDocument, "items[0].id");
    Refused(OneRecord(R"j({"id": 3, "name": "Rock", "slots": [], "ground_size": [1, 1, 1]})j"), ErrorCode::InvalidDocument, "items[0].id");
    Refused(OneRecord(R"j({"id": "rock", "slots": [], "ground_size": [1, 1, 1]})j"), ErrorCode::InvalidDocument, "items[0].name");
    Refused(OneRecord(R"j({"id": "rock", "name": "Rock", "ground_size": [1, 1, 1]})j"), ErrorCode::InvalidDocument, "items[0].slots");
    Refused(OneRecord(R"j({"id": "rock", "name": "Rock", "slots": []})j"), ErrorCode::InvalidDocument, "items[0].ground_size");
    Refused(OneRecord(std::string(kPlain) + ", " + std::string(kPlain)), ErrorCode::InvalidDocument, "items[1].id");
    Refused(PlainWith(R"j("weapon": "/weapons/w.json")j"), ErrorCode::InvalidReference, "items[0].weapon");
    Refused(PlainWith(R"j("weapon": "C:/weapons/w.json")j"), ErrorCode::InvalidReference, "items[0].weapon");
    Refused(PlainWith(R"j("weapon": "..\\weapons\\w.json")j"), ErrorCode::InvalidReference, "items[0].weapon");
    // One way to write each file (the model viewer's gyo.model_events, the same rules).
    Refused(PlainWith(R"j("weapon": "./weapons/w.json")j"), ErrorCode::InvalidReference, "items[0].weapon");
    Refused(PlainWith(R"j("weapon": "weapons//w.json")j"), ErrorCode::InvalidReference, "items[0].weapon");
    Refused(PlainWith(R"j("weapon": "weapons/../w.json")j"), ErrorCode::InvalidReference, "items[0].weapon");
    CHECK(ParseItemDocument(PlainWith(R"j("weapon": "../../weapons/w.json")j")).has_value());
}

TEST_CASE("records the document cannot keep are not written") {
    std::vector<ItemFields> items = Parse(ShippedText());
    items[2].id = items[0].id;
    CHECK_FALSE(ItemDocumentText(items).has_value());
    items[2].id = "";
    CHECK_FALSE(ItemDocumentText(items).has_value());
    items[2].id = "patchwood_ak";
    items[2].weapon = "/absolute/weapon.json";
    const auto text = ItemDocumentText(items);
    REQUIRE_FALSE(text.has_value());
    CHECK(text.error().code == ErrorCode::InvalidReference);
    items[2].weapon.reset();
    items[2].color = Triple{0.0, 2.0, 0.0};
    CHECK_FALSE(ItemDocumentText(items).has_value());
}

TEST_CASE("the field table names every field once, in the order the document writes them") {
    std::vector<std::string_view> names;
    for (const FieldInfo& info : Fields()) names.push_back(info.name);
    CHECK(names == std::vector<std::string_view>{"name", "description", "slots", "weapon", "stack", "caliber",
                                                 "container", "ground_size", "color"});
    CHECK(FindField("id") == nullptr);
    CHECK(FindField("ammo.caliber") == nullptr);
    CHECK_FALSE(FindField("name")->optional);
    CHECK(FindField("color")->optional);
}

} // namespace item_editor_tests
