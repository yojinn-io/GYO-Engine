// One record: reading an item.json of version 4, its fields and their limits, the rules between them, and writing it
// back with what did not change kept as written.

#include "TestSupport.hpp"

#include "item_editor/ItemRecord.hpp"

#include <string>

namespace item_editor_tests {
namespace {

using namespace item_editor;

ItemFile Read(const std::string_view text) {
    auto file = ReadItem(text);
    REQUIRE_MESSAGE(file.has_value(), (file.has_value() ? "" : file.error().detail));
    return std::move(file).value();
}

ItemFile ReadFixture(const std::string& id) {
    return Read(ReadText(kContent / "items" / id / "item.json"));
}

std::string Write(const ItemFields& fields, const ItemFile& read) {
    auto text = WriteItem(fields, read);
    REQUIRE(text.has_value());
    return std::move(text).value();
}

// Sets the field to the JSON value; whether it took it.
bool TrySet(ItemFields& fields, const Field field, const std::string_view json) {
    const JsonValue value(json);
    return SetField(fields, field, value.Get()).has_value();
}

void Set(ItemFields& fields, const Field field, const std::string_view json) {
    const JsonValue value(json);
    const auto set = SetField(fields, field, value.Get());
    REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? "" : set.error().detail));
}

constexpr std::string_view kMinimal =
    R"({ "version": 4, "id": "box", "name": { "line": "item.box.name", "text": "Box" }, "slots": ["pocket"],)"
    R"( "ground": { "size": [0.10, 0.2, 0.3] } })";

} // namespace

TEST_CASE("an item file is read into its fields") {
    const ItemFile ammo = ReadFixture("nail_ammo");
    CHECK(ammo.fields.id == "nail_ammo");
    CHECK(ammo.fields.name == Line{"item.nail_ammo.name", "釘"});
    CHECK_FALSE(ammo.fields.description.has_value());
    CHECK(ammo.fields.slots == std::vector<std::string>{"pocket", "pack"});
    CHECK(ammo.fields.stack == 60U);
    CHECK(ammo.fields.caliber == "nail");
    CHECK(ammo.fields.groundSize == Triple{0.2, 0.12, 0.15});
    CHECK(ammo.fields.color == Triple{0.75, 0.6, 0.2});

    const ItemFile pack = ReadFixture("pack_basic");
    REQUIRE(pack.fields.container.size() == 6);
    CHECK(pack.fields.container[0] == ContainerSlot{"pack_1", "pack"});
    CHECK_FALSE(pack.fields.stack.has_value());

    const ItemFile weapon = ReadFixture("nailer_v2");
    CHECK(weapon.fields.weapon == "nailer_v2/weapon.json");
}

TEST_CASE("a file left alone is written back member for member, numbers as written") {
    const ItemFile file = Read(kMinimal);
    const std::string text = Write(file.fields, file);
    CHECK(text == "{\n"
                  "  \"version\": 4,\n"
                  "  \"id\": \"box\",\n"
                  "  \"name\": {\"line\":\"item.box.name\",\"text\":\"Box\"},\n"
                  "  \"slots\": [\"pocket\"],\n"
                  "  \"ground\": {\"size\":[0.10,0.2,0.3]}\n"
                  "}\n");
    // Written again, it does not move.
    CHECK(Write(Read(text).fields, Read(text)) == text);
}

TEST_CASE("text beyond ASCII is written as it is, not escaped") {
    const ItemFile file = ReadFixture("patchwood_ak");
    const std::string text = Write(file.fields, file);
    CHECK(text.find("パッチウッド AK") != std::string::npos);
    CHECK(Read(text).fields == file.fields);
}

TEST_CASE("a changed member is written from its field; the others keep their text") {
    const ItemFile file = Read(kMinimal);
    ItemFields fields = file.fields;
    Set(fields, Field::Name, R"("Crate")");
    const std::string text = Write(fields, file);
    CHECK(text.find(R"("name": {"line":"item.box.name","text":"Crate"})") != std::string::npos);
    CHECK(text.find("[0.10,0.2,0.3]") != std::string::npos);
    CHECK(Read(text).fields == fields);
}

TEST_CASE("an added member goes where version 4 orders it; a removed one is left out") {
    const ItemFile file = Read(kMinimal);
    ItemFields fields = file.fields;
    Set(fields, Field::Description, R"("A small box.")");
    Set(fields, Field::Stack, "5");
    Set(fields, Field::Color, "[1, 0, 0.5]");
    const std::string text = Write(fields, file);
    CHECK(text == "{\n"
                  "  \"version\": 4,\n"
                  "  \"id\": \"box\",\n"
                  "  \"name\": {\"line\":\"item.box.name\",\"text\":\"Box\"},\n"
                  "  \"description\": {\"line\":\"item.box.description\",\"text\":\"A small box.\"},\n"
                  "  \"slots\": [\"pocket\"],\n"
                  "  \"stack\": 5,\n"
                  "  \"ground\": {\"size\":[0.10,0.2,0.3]},\n"
                  "  \"look\": {\"color\":[1.0,0.0,0.5]}\n"
                  "}\n");
    const ItemFile added = Read(text);
    CHECK(added.fields == fields);

    ItemFields removed = added.fields;
    Set(removed, Field::Description, "null");
    Set(removed, Field::Stack, "null");
    Set(removed, Field::Color, "null");
    CHECK(Read(Write(removed, added)).fields == file.fields);
    CHECK(Write(removed, added).find("description") == std::string::npos);
}

TEST_CASE("a description keeps its line id when its text changes") {
    const ItemFile file = Read(
        R"({ "version": 4, "id": "box", "name": { "line": "n", "text": "Box" }, "description": { "line": "d.box", "text": "old" },)"
        R"( "slots": ["pocket"], "ground": { "size": [1, 1, 1] } })");
    ItemFields fields = file.fields;
    Set(fields, Field::Description, R"("new")");
    CHECK(fields.description == Line{"d.box", "new"});
}

TEST_CASE("a container is written one slot a line") {
    const ItemFile file = Read(kMinimal);
    ItemFields fields = file.fields;
    Set(fields, Field::Container, R"([{"name": "a", "kind": "pocket"}, {"name": "b", "kind": "pack"}])");
    const std::string text = Write(fields, file);
    CHECK(text.find("  \"container\": [\n"
                    "    {\"name\":\"a\",\"kind\":\"pocket\"},\n"
                    "    {\"name\":\"b\",\"kind\":\"pack\"}\n"
                    "  ],\n"
                    "  \"ground\"") != std::string::npos);
    CHECK(Read(text).fields == fields);
}

TEST_CASE("a field refuses a value out of its limits and stays as it was") {
    ItemFields fields = Read(kMinimal).fields;
    const ItemFields before = fields;

    CHECK(TrySet(fields, Field::Name, "\"" + std::string(128, 'a') + "\""));
    CHECK_FALSE(TrySet(fields, Field::Name, "\"" + std::string(129, 'a') + "\""));
    CHECK_FALSE(TrySet(fields, Field::Name, R"("")"));
    CHECK_FALSE(TrySet(fields, Field::Name, "null"));
    CHECK_FALSE(TrySet(fields, Field::Name, "3"));

    CHECK(TrySet(fields, Field::Description, "\"" + std::string(1024, 'a') + "\""));
    CHECK_FALSE(TrySet(fields, Field::Description, "\"" + std::string(1025, 'a') + "\""));

    CHECK(TrySet(fields, Field::Stack, "1"));
    CHECK(TrySet(fields, Field::Stack, "4294967295"));
    CHECK_FALSE(TrySet(fields, Field::Stack, "0"));
    CHECK_FALSE(TrySet(fields, Field::Stack, "4294967296"));
    CHECK_FALSE(TrySet(fields, Field::Stack, "1.5"));
    CHECK_FALSE(TrySet(fields, Field::Stack, "-1"));

    CHECK(TrySet(fields, Field::Slots, R"(["pack", "pack"])"));
    CHECK_FALSE(TrySet(fields, Field::Slots, "[]"));
    CHECK_FALSE(TrySet(fields, Field::Slots, "\"pack\""));
    CHECK_FALSE(TrySet(fields, Field::Slots, "[\"" + std::string(33, 'k') + "\"]"));

    CHECK(TrySet(fields, Field::Weapon, R"("nailer_v2/weapon.json")"));
    CHECK_FALSE(TrySet(fields, Field::Weapon, R"("../weapon.json")"));
    CHECK_FALSE(TrySet(fields, Field::Weapon, R"("a//weapon.json")"));
    CHECK_FALSE(TrySet(fields, Field::Weapon, R"("c:/weapon.json")"));
    CHECK_FALSE(TrySet(fields, Field::Weapon, R"("a\\weapon.json")"));

    CHECK(TrySet(fields, Field::Caliber, "\"" + std::string(32, 'c') + "\""));
    CHECK_FALSE(TrySet(fields, Field::Caliber, "\"" + std::string(33, 'c') + "\""));

    CHECK_FALSE(TrySet(fields, Field::Container, R"([{"name": "a", "kind": "k"}, {"name": "a", "kind": "j"}])"));
    CHECK_FALSE(TrySet(fields, Field::Container, R"([{"name": "a"}])"));
    CHECK_FALSE(TrySet(fields, Field::Container, R"([{"name": "a", "kind": "k", "more": 1}])"));
    CHECK_FALSE(TrySet(fields, Field::Container, "[]"));

    CHECK_FALSE(TrySet(fields, Field::GroundSize, "[0, 1, 1]"));
    CHECK_FALSE(TrySet(fields, Field::GroundSize, "[1, 1]"));
    CHECK_FALSE(TrySet(fields, Field::GroundSize, "[1e-50, 1, 1]")); // zero in single precision
    CHECK_FALSE(TrySet(fields, Field::GroundSize, "[1e39, 1, 1]"));  // not finite in single precision
    CHECK_FALSE(TrySet(fields, Field::GroundSize, "null"));

    CHECK(TrySet(fields, Field::Color, "[0, 1, 0.5]"));
    CHECK_FALSE(TrySet(fields, Field::Color, "[0, 1.001, 0.5]"));
    CHECK_FALSE(TrySet(fields, Field::Color, "[-0.001, 1, 0.5]"));

    fields = before;
    const JsonValue tooLong("\"" + std::string(129, 'a') + "\"");
    const auto refused = SetField(fields, Field::Name, tooLong.Get());
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidValue);
    CHECK(refused.error().detail.find("name") == 0);
    CHECK(fields == before);
}

TEST_CASE("the fields an edit names: not id, not a line id") {
    CHECK(Fields().size() == 9);
    for (const FieldInfo& info : Fields()) CHECK(FindField(info.name) == &info);
    CHECK(FindField("id") == nullptr);
    CHECK(FindField("name.line") == nullptr);
    CHECK(FindField("version") == nullptr);
    CHECK(FindField("stack")->optional);
    CHECK_FALSE(FindField("ground.size")->optional);
}

TEST_CASE("a field's value as JSON") {
    const ItemFields ammo = ReadFixture("nail_ammo").fields;
    CHECK(FieldText(ammo, Field::Name) == R"("釘")");
    CHECK(FieldText(ammo, Field::Stack) == "60");
    CHECK(FieldText(ammo, Field::Slots) == R"(["pocket","pack"])");
    CHECK(FieldText(ammo, Field::Weapon) == "null");
    CHECK(FieldText(ammo, Field::Container) == "null");
    CHECK(FieldText(ammo, Field::Caliber) == R"("nail")");
}

TEST_CASE("the rules between the fields of a record") {
    ItemFields fields = Read(kMinimal).fields;
    CHECK(CheckRecord(fields).empty());

    Set(fields, Field::Caliber, R"("nail")");
    REQUIRE(CheckRecord(fields).size() == 1);
    CHECK(CheckRecord(fields)[0].field == "stack");
    Set(fields, Field::Stack, "10");
    CHECK(CheckRecord(fields).empty());

    Set(fields, Field::Weapon, R"("nailer_v2/weapon.json")");
    CHECK(CheckRecord(fields).size() == 1);
    Set(fields, Field::Weapon, "null");

    Set(fields, Field::Container, R"([{"name": "a", "kind": "k"}])");
    REQUIRE(CheckRecord(fields).size() == 1);
    CHECK(CheckRecord(fields)[0].item == "box");
}

TEST_CASE("a file breaking a rule between fields still opens, to be mended") {
    const ItemFile file = Read(
        R"({ "version": 4, "id": "box", "name": { "line": "n", "text": "Box" }, "slots": ["pocket"], "stack": 3,)"
        R"( "weapon": "w.json", "ground": { "size": [1, 1, 1] } })");
    CHECK(CheckRecord(file.fields).size() == 1);
}

TEST_CASE("a file that is not an item of version 4 does not open") {
    const auto refused = [](const std::string_view text) {
        const auto file = ReadItem(text);
        return !file.has_value() && file.error().code == ErrorCode::InvalidItem;
    };
    const std::string name = R"("name": { "line": "n", "text": "Box" })";
    const std::string tail = R"("slots": ["pocket"], "ground": { "size": [1, 1, 1] } })";
    CHECK_FALSE(refused(R"({ "version": 4, "id": "box", )" + name + ", " + tail));
    CHECK(refused("not json"));
    CHECK(refused("[]"));
    CHECK(refused(R"({ "version": 3, "id": "box", )" + name + ", " + tail));
    CHECK(refused(R"({ "id": "box", )" + name + ", " + tail));
    CHECK(refused(R"({ "version": 4, )" + name + ", " + tail));
    CHECK(refused(R"({ "version": 4, "id": "", )" + name + ", " + tail));
    CHECK(refused(R"({ "version": 4, "id": ")" + std::string(65, 'i') + "\", " + name + ", " + tail));
    CHECK(refused(R"({ "version": 4, "id": "box", "price": 3, )" + name + ", " + tail));
    CHECK(refused(R"({ "version": 4, "id": "box", "name": { "line": "n", "text": "Box", "more": 1 }, )" + tail));
    CHECK(refused(R"({ "version": 4, "id": "box", "name": { "line": ")" + std::string(65, 'l') + R"(", "text": "Box" }, )" + tail));
    CHECK(refused(R"({ "version": 4, "id": "box", "name": { "text": "Box" }, )" + tail));
    CHECK(refused(R"({ "version": 4, "id": "box", )" + tail));
    CHECK(refused(R"({ "version": 4, "id": "box", )" + name + R"(, "ground": { "size": [1, 1, 1] } })"));
    CHECK(refused(R"({ "version": 4, "id": "box", )" + name + R"(, "slots": ["pocket"] })"));
    CHECK(refused(R"({ "version": 4, "id": "box", )" + name + R"(, "slots": ["pocket"], "ground": { "size": [1, 1, 1], "more": 1 } })"));
    CHECK(refused(R"({ "version": 4, "id": "box", )" + name + R"(, "look": { "colour": [1, 1, 1] }, )" + tail));
    CHECK(refused(R"({ "version": 4, "id": "box", )" + name + R"(, "ammo": {}, )" + tail));
    CHECK(refused(R"({ "version": 4, "id": "box", )" + name + R"(, "container": [], )" + tail));
}

TEST_CASE("look without a colour and ammo with more than a caliber open, and are kept when left alone") {
    const ItemFile file = Read(
        R"({ "version": 4, "id": "box", "name": { "line": "n", "text": "Box" }, "slots": ["pocket"], "stack": 2,)"
        R"( "ammo": { "caliber": "c", "note": 1 }, "ground": { "size": [1, 1, 1] }, "look": {} })");
    CHECK_FALSE(file.fields.color.has_value());
    const std::string text = Write(file.fields, file);
    CHECK(text.find(R"("look": {})") != std::string::npos);
    CHECK(text.find(R"("ammo": {"caliber":"c","note":1})") != std::string::npos);
}

} // namespace item_editor_tests
