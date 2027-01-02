// build and check with the item_db converter: an item database made into the game's item table and one item file per
// record, every rule of the document and of the game refused with nothing written, a broken weapon reference refused,
// and what a build no longer makes taken out by the output record.
#include "TestSupport.hpp"

#include "asset_builder/Build.hpp"
#include "asset_builder/OutputRecord.hpp"

#include "engine/asset/Catalog.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace asset_builder;
using namespace asset_builder_tests;
namespace Asset = GYO::Engine::Asset;
namespace fs = std::filesystem;

namespace {

constexpr std::string_view kCatalog = R"({
  "version": 1,
  "assets": [
    {"id": "game.character", "type": "text", "path": "characters/player/character.json"}
  ]
}
)";

constexpr std::string_view kManifest = R"({
  "schema": "gyo.asset_build",
  "version": 1,
  "builds": [
    {
      "source": "items/items.item_db.json",
      "outputs": {
        "list": { "id": "game.items", "path": "items/items.json", "format": "object_fps_pvp.items", "version": 1 },
        "item": { "id": "game.item.{id}", "path": "items/{id}/item.json", "format": "object_fps_pvp.item", "version": 6 }
      },
      "params": { "weapons": "weapons/weapons.json", "character": "characters/player/character.json" }
    }
  ]
}
)";

// A gun, its ammunition and a bag: the character holds a primary and a backpack, the bag pack and pocket slots.
constexpr std::string_view kDocument = R"({
  "schema": "gyo.item_db",
  "version": 1,
  "items": [
    { "id": "gun", "name": "Gun", "counter": "pcs", "description": "A gun.", "slots": ["primary", "pack"], "weapon": "../weapons/gun/weapon.json",
      "ground_size": [0.5, 0.12, 0.20], "color": [0.35, 0.35, 0.4] },
    { "id": "ammo", "name": "Ammo", "counter": "rds", "slots": ["pocket", "pack"], "stack": 60, "caliber": "nail", "ground_size": [0.2, 0.12, 0.15] },
    { "id": "bag", "name": "Bag", "counter": "bags", "slots": ["backpack"], "container": [{ "name": "pack_1", "kind": "pack" }, { "name": "pocket_1", "kind": "pocket" }],
      "ground_size": [0.4, 0.5, 0.25], "color": [0.3, 0.35, 0.25] }
  ]
}
)";

constexpr std::string_view kExpectedList =
    "{\n  \"version\": 1,\n  \"items\": [\n    \"gun/item.json\",\n    \"ammo/item.json\",\n    \"bag/item.json\"\n  ]\n}\n";

constexpr std::string_view kExpectedGun =
    "{\n  \"version\": 6,\n  \"id\": \"gun\",\n"
    "  \"name\": {\"line\": \"item.gun.name\", \"text\": \"Gun\"},\n"
    "  \"counter\": {\"line\": \"item.gun.counter\", \"text\": \"pcs\"},\n"
    "  \"description\": {\"line\": \"item.gun.description\", \"text\": \"A gun.\"},\n"
    "  \"slots\": [\"primary\", \"pack\"],\n  \"weapon\": \"gun/weapon.json\",\n"
    "  \"ground\": {\"size\": [0.5, 0.12, 0.20]},\n  \"look\": {\"color\": [0.35, 0.35, 0.4]}\n}\n";

constexpr std::string_view kExpectedAmmo =
    "{\n  \"version\": 6,\n  \"id\": \"ammo\",\n  \"name\": {\"line\": \"item.ammo.name\", \"text\": \"Ammo\"},\n"
    "  \"counter\": {\"line\": \"item.ammo.counter\", \"text\": \"rds\"},\n"
    "  \"slots\": [\"pocket\", \"pack\"],\n  \"stack\": 60,\n  \"ammo\": {\"caliber\": \"nail\"},\n"
    "  \"ground\": {\"size\": [0.2, 0.12, 0.15]}\n}\n";

constexpr std::string_view kExpectedBag =
    "{\n  \"version\": 6,\n  \"id\": \"bag\",\n  \"name\": {\"line\": \"item.bag.name\", \"text\": \"Bag\"},\n"
    "  \"counter\": {\"line\": \"item.bag.counter\", \"text\": \"bags\"},\n"
    "  \"slots\": [\"backpack\"],\n"
    "  \"container\": [{\"name\": \"pack_1\", \"kind\": \"pack\"}, {\"name\": \"pocket_1\", \"kind\": \"pocket\"}],\n"
    "  \"ground\": {\"size\": [0.4, 0.5, 0.25]},\n  \"look\": {\"color\": [0.3, 0.35, 0.25]}\n}\n";

constexpr std::string_view kDocumentPath = "items/items.item_db.json";

struct Fixture final {
    fs::path root;

    explicit Fixture(const std::string& name) : root(WorkDirectory("items-" + name)) {
        WriteContent(root, {{"asset_catalog.json", std::string(kCatalog)}});
        WriteText(root / "asset_build.json", std::string(kManifest));
        WriteText(root / kDocumentPath, std::string(kDocument));
        WriteText(root / "weapons/weapons.json", R"({ "version": 1, "weapons": ["gun/weapon.json", "rifle/weapon.json"] })");
        WriteText(root / "weapons/gun/weapon.json", "{}\n");
        WriteText(root / "weapons/rifle/weapon.json", "{}\n");
        WriteText(root / "weapons/spare/weapon.json", "{}\n");
        WriteText(root / "other/weapon.json", "{}\n");
        WriteText(root / "characters/player/character.json",
                  R"({ "version": 6, "equipment_slots": [{ "name": "primary", "kind": "primary" }, { "name": "backpack", "kind": "backpack" }] })");
    }

    [[nodiscard]] BuildRequest Request(std::optional<std::string> source = std::nullopt) const {
        return BuildRequest{Utf8(root), std::move(source)};
    }

    void Edit(const std::string_view path, const std::string_view from, const std::string_view to) const {
        WriteText(root / path, Replaced(ReadText(root / path), from, to));
    }

    [[nodiscard]] Asset::Content Content() const {
        auto content = Asset::ReadContent(Utf8(root));
        REQUIRE(content.has_value());
        return std::move(content).value();
    }

    [[nodiscard]] OutputRecord Record() const {
        auto record = ParseOutputRecord(ReadText(root / std::string(kOutputRecordName)));
        REQUIRE(record.has_value());
        return std::move(record).value();
    }
};

// The refusal of a build, which writes nothing; check refuses the same way.
Error Refusal(const Fixture& fixture) {
    const auto before = Snapshot(fixture.root);
    const auto built = Build(fixture.Request());
    REQUIRE_FALSE(built.has_value());
    CHECK(Snapshot(fixture.root) == before);
    const auto checked = Check(fixture.Request());
    REQUIRE_FALSE(checked.has_value());
    CHECK(checked.error().code == built.error().code);
    return built.error();
}

// The refusal of the fixture's document with one change.
Error DocumentRefusal(const std::string& name, const std::string_view from, const std::string_view to) {
    const Fixture fixture(name);
    fixture.Edit(kDocumentPath, from, to);
    return Refusal(fixture);
}

std::string Ids(const Asset::Content& content) {
    std::string ids;
    for (const Asset::Catalog& catalog : content.catalogs) {
        for (const Asset::CatalogEntry& entry : catalog.assets) ids += entry.id.Text() + " ";
    }
    return ids;
}

const std::vector<RecordedOutput> kRecorded{{"game.items", "items/items.json"},
                                            {"game.item.gun", "items/gun/item.json"},
                                            {"game.item.ammo", "items/ammo/item.json"},
                                            {"game.item.bag", "items/bag/item.json"}};

constexpr std::string_view kSpareDocument =
    R"({ "schema": "gyo.item_db", "version": 1, "items": [{ "id": "kit", "name": "Kit", "counter": "kits", "slots": ["backpack"], "ground_size": [1, 1, 1] }] })";

constexpr std::string_view kSpareBuild = R"(
    {
      "source": "spare/spare.item_db.json",
      "outputs": {
        "list": { "id": "game.spare", "path": "spare/items.json", "format": "object_fps_pvp.items", "version": 1 },
        "item": { "id": "game.spare.{id}", "path": "spare/{id}/item.json", "format": "object_fps_pvp.item", "version": 6 }
      },
      "params": { "weapons": "weapons/weapons.json", "character": "characters/player/character.json" }
    })";

// A second build after the fixture's, its database one kit.
void AddSpare(const Fixture& fixture) {
    WriteText(fixture.root / "spare/spare.item_db.json", std::string(kSpareDocument));
    fixture.Edit("asset_build.json", "\n  ]\n}", "," + std::string(kSpareBuild) + "\n  ]\n}");
}

} // namespace

TEST_CASE("AB-items: a build writes the item table and one item file per record, and records what it made") {
    const Fixture fixture("outputs");
    const auto built = Build(fixture.Request());
    REQUIRE(built.has_value());
    CHECK(built->written == std::vector<std::string>{"items/items.json", "items/gun/item.json", "items/ammo/item.json",
                                                     "items/bag/item.json", "asset_catalog.json", "asset_build.outputs.json"});
    CHECK(built->registered == std::vector<std::string>{"game.items", "game.item.gun", "game.item.ammo", "game.item.bag"});
    CHECK(built->removed.empty());
    CHECK(ReadText(fixture.root / "items/items.json") == kExpectedList);
    CHECK(ReadText(fixture.root / "items/gun/item.json") == kExpectedGun);
    CHECK(ReadText(fixture.root / "items/ammo/item.json") == kExpectedAmmo);
    CHECK(ReadText(fixture.root / "items/bag/item.json") == kExpectedBag);
    const Asset::Content content = fixture.Content();
    for (const RecordedOutput& output : kRecorded) {
        const Asset::CatalogEntry* entry = Entry(content, output.id);
        REQUIRE(entry != nullptr);
        CHECK(entry->type == "text");
        CHECK(entry->path == output.path);
    }
    CHECK(fixture.Record() == OutputRecord{{{"items/items.item_db.json", kRecorded}}});
    const auto checked = Check(fixture.Request());
    REQUIRE(checked.has_value());
    CHECK(checked->UpToDate());

    // Again: nothing is written, the record included.
    const auto before = Snapshot(fixture.root);
    const auto again = Build(fixture.Request());
    REQUIRE(again.has_value());
    CHECK(again->written.empty());
    CHECK(again->unchanged.size() == 4);
    CHECK(Snapshot(fixture.root) == before);
}

TEST_CASE("AB-items: a member written null is one not written, as the item editor reads it") {
    const Fixture fixture("null");
    fixture.Edit(kDocumentPath, "\"stack\": 60, \"caliber\": \"nail\",", "\"stack\": 60, \"caliber\": \"nail\", \"weapon\": null, \"color\": null,");
    REQUIRE(Build(fixture.Request()).has_value());
    CHECK(ReadText(fixture.root / "items/ammo/item.json") == kExpectedAmmo);
}

TEST_CASE("AB-items: a document the item editor does not take is refused and nothing is written") {
    using enum ErrorCode;
    CHECK(DocumentRefusal("doc-root", "\"items\": [", "\"notes\": 1,\n  \"items\": [").detail == "items/items.item_db.json: notes");
    CHECK(DocumentRefusal("doc-member", "\"name\": \"Ammo\",", "\"name\": \"Ammo\", \"price\": 1,").detail ==
          "items/items.item_db.json: items[1].price");
    CHECK(DocumentRefusal("doc-missing", "\"name\": \"Ammo\",", "").detail == "items/items.item_db.json: items[1].name");
    CHECK(DocumentRefusal("doc-empty-id", "\"id\": \"ammo\"", "\"id\": \"\"").detail == "items/items.item_db.json: items[1].id");
    CHECK(DocumentRefusal("doc-twice", "\"id\": \"ammo\"", "\"id\": \"gun\"").detail == "items/items.item_db.json: items[1].id");
    CHECK(DocumentRefusal("doc-stack", "\"stack\": 60", "\"stack\": -1").detail == "items/items.item_db.json: items[1].stack");
    CHECK(DocumentRefusal("doc-slots", "\"slots\": [\"backpack\"]", "\"slots\": [1]").detail ==
          "items/items.item_db.json: items[2].slots[0]");
    CHECK(DocumentRefusal("doc-container", "{ \"name\": \"pack_1\", \"kind\": \"pack\" }", "{ \"name\": \"pack_1\" }").detail ==
          "items/items.item_db.json: items[2].container[0]");
    CHECK(DocumentRefusal("doc-ground", "[0.2, 0.12, 0.15]", "[0.2, 0.12]").detail == "items/items.item_db.json: items[1].ground_size");
    CHECK(DocumentRefusal("doc-color", "[0.35, 0.35, 0.4]", "[0.35, 1.5, 0.4]").detail == "items/items.item_db.json: items[0].color");
    CHECK(DocumentRefusal("doc-weapon", "\"../weapons/gun/weapon.json\"", "\"\"").detail == "items/items.item_db.json: items[0].weapon");
    for (const auto& [name, from, to] : std::vector<std::tuple<std::string, std::string, std::string>>{
             {"doc-root", "\"items\": [", "\"notes\": 1,\n  \"items\": ["},
             {"doc-stack", "\"stack\": 60", "\"stack\": 1.5"},
             {"doc-name", "\"name\": \"Ammo\"", "\"name\": null"}}) {
        CAPTURE(name);
        CHECK(DocumentRefusal(name, from, to).code == InvalidDocument);
    }
}

TEST_CASE("AB-items: every value the game does not take is refused, naming the record, and nothing is written") {
    struct Case final {
        std::string name;
        std::string from;
        std::string to;
        std::string where;
    };
    const std::vector<Case> cases{
        {"id", "\"id\": \"ammo\"", "\"id\": \"" + std::string(65, 'a') + "\"", "items[1] (" + std::string(65, 'a') + ").id"},
        {"name-empty", "\"name\": \"Ammo\"", "\"name\": \"\"", "items[1] (ammo).name"},
        {"name-long", "\"name\": \"Ammo\"", "\"name\": \"" + std::string(129, 'n') + "\"", "items[1] (ammo).name"},
        {"counter-missing", "\"counter\": \"rds\",", "", "items[1] (ammo).counter"},
        {"counter-empty", "\"counter\": \"rds\"", "\"counter\": \"\"", "items[1] (ammo).counter"},
        {"counter-long", "\"counter\": \"rds\"", "\"counter\": \"" + std::string(33, 'c') + "\"", "items[1] (ammo).counter"},
        {"description-empty", "\"description\": \"A gun.\"", "\"description\": \"\"", "items[0] (gun).description"},
        {"description-long", "\"description\": \"A gun.\"", "\"description\": \"" + std::string(1025, 'd') + "\"",
         "items[0] (gun).description"},
        {"slots-none", "\"slots\": [\"backpack\"]", "\"slots\": []", "items[2] (bag).slots"},
        {"slot-long", "\"slots\": [\"backpack\"]", "\"slots\": [\"" + std::string(33, 'k') + "\"]", "items[2] (bag).slots[0]"},
        {"stack-zero", "\"stack\": 60", "\"stack\": 0", "items[1] (ammo).stack"},
        {"stack-large", "\"stack\": 60", "\"stack\": 4294967296", "items[1] (ammo).stack"},
        {"caliber-empty", "\"caliber\": \"nail\"", "\"caliber\": \"\"", "items[1] (ammo).caliber"},
        {"caliber-long", "\"caliber\": \"nail\"", "\"caliber\": \"" + std::string(33, 'c') + "\"", "items[1] (ammo).caliber"},
        {"ammo-without-stack", "\"stack\": 60, ", "", "items[1] (ammo).caliber"},
        {"weapon-with-stack", "\"weapon\": \"../weapons/gun/weapon.json\",", "\"weapon\": \"../weapons/gun/weapon.json\", \"stack\": 1,",
         "items[0] (gun).stack"},
        {"container-empty", "\"container\": [{ \"name\": \"pack_1\", \"kind\": \"pack\" }, { \"name\": \"pocket_1\", \"kind\": \"pocket\" }]",
         "\"container\": []", "items[2] (bag).container"},
        {"container-with-stack", "\"slots\": [\"backpack\"],", "\"slots\": [\"backpack\"], \"stack\": 2,", "items[2] (bag).container"},
        {"container-name-twice", "\"name\": \"pocket_1\"", "\"name\": \"pack_1\"", "items[2] (bag).container[1].name"},
        {"container-name-long", "\"name\": \"pocket_1\"", "\"name\": \"" + std::string(33, 'p') + "\"", "items[2] (bag).container[1].name"},
        {"container-kind-empty", "\"kind\": \"pocket\"", "\"kind\": \"\"", "items[2] (bag).container[1].kind"},
        {"ground-zero", "[0.2, 0.12, 0.15]", "[0.2, 0, 0.15]", "items[1] (ammo).ground_size"},
        {"ground-below-float", "[0.2, 0.12, 0.15]", "[0.2, 1e-50, 0.15]", "items[1] (ammo).ground_size"},
        {"ground-above-float", "[0.2, 0.12, 0.15]", "[0.2, 1e300, 0.15]", "items[1] (ammo).ground_size"},
        {"slot-no-place", "\"slots\": [\"backpack\"]", "\"slots\": [\"holster\"]", "items[2] (bag).slots[0]: holster"},
        {"weapon-not-listed", "\"../weapons/gun/weapon.json\"", "\"../weapons/spare/weapon.json\"",
         "items[0] (gun).weapon: spare/weapon.json is not in weapons/weapons.json"},
        {"weapon-outside", "\"../weapons/gun/weapon.json\"", "\"../other/weapon.json\"", "items[0] (gun).weapon: other/weapon.json"},
    };
    for (const Case& each : cases) {
        CAPTURE(each.name);
        const Error error = DocumentRefusal("game-" + each.name, each.from, each.to);
        CHECK(error.code == ErrorCode::GameRule);
        CHECK(error.detail == "items/items.item_db.json: " + each.where);
    }
    // The game's item table names an item: an empty database is the editor's, not the game's.
    const Fixture fixture("game-none");
    WriteText(fixture.root / kDocumentPath, R"({ "schema": "gyo.item_db", "version": 1, "items": [] })");
    const Error error = Refusal(fixture);
    CHECK(error.code == ErrorCode::GameRule);
    CHECK(error.detail == "items/items.item_db.json: items");
}

TEST_CASE("AB-items: the longest id the game takes is taken, with a description too") {
    const Fixture fixture("line");
    fixture.Edit(kDocumentPath, "\"id\": \"gun\"", "\"id\": \"" + std::string(64, 'g') + "\"");
    fixture.Edit(kDocumentPath, "\"id\": \"ammo\"", "\"id\": \"" + std::string(64, 'a') + "\"");
    CHECK(Build(fixture.Request()).has_value());
}

TEST_CASE("AB-items: a weapon reference that names no content file, or no file, is refused with what was written") {
    struct Case final {
        std::string name;
        std::string written;
    };
    for (const Case& each : std::vector<Case>{{"absolute", "/weapons/gun/weapon.json"},
                                              {"backslash", "..\\\\weapons\\\\gun\\\\weapon.json"},
                                              {"drive", "C:/weapons/gun/weapon.json"},
                                              {"above", "../../weapons/gun/weapon.json"},
                                              {"missing", "../weapons/none/weapon.json"}}) {
        CAPTURE(each.name);
        const Error error = DocumentRefusal("ref-" + each.name, "\"../weapons/gun/weapon.json\"", "\"" + each.written + "\"");
        CHECK(error.code == ErrorCode::InvalidReference);
        CHECK(error.detail.find("items/items.item_db.json: items[0] (gun).weapon: ") != std::string::npos);
    }
}

TEST_CASE("AB-items: the converter's outputs are written in the manifest once and per record as it makes them") {
    const Fixture fixture("roles");
    SUBCASE("the table per record") { fixture.Edit("asset_build.json", "\"game.items\", \"path\": \"items/items.json\"", "\"game.items.{id}\", \"path\": \"items/{id}.json\""); }
    SUBCASE("the item once") { fixture.Edit("asset_build.json", "\"game.item.{id}\", \"path\": \"items/{id}/item.json\"", "\"game.item\", \"path\": \"items/item.json\""); }
    const Error error = Refusal(fixture);
    CHECK(error.code == ErrorCode::InvalidManifest);
}

TEST_CASE("AB-items: a record whose expanded id or path the manifest does not take is refused, naming the record") {
    SUBCASE("an id no asset id takes") {
        const Error error = DocumentRefusal("expand-id", "\"id\": \"ammo\"", "\"id\": \"Ammo\"");
        CHECK(error.code == ErrorCode::InvalidManifest);
        CHECK(error.detail == "items/items.item_db.json: outputs.item of the record Ammo: game.item.Ammo");
    }
    SUBCASE("an item file outside the table's folder") {
        const Fixture fixture("expand-folder");
        fixture.Edit("asset_build.json", "\"items/{id}/item.json\"", "\"things/{id}/item.json\"");
        const Error error = Refusal(fixture);
        CHECK(error.code == ErrorCode::InvalidManifest);
        CHECK(error.detail == "items/items.item_db.json: outputs.item of items[0] (gun): things/gun/item.json");
    }
    SUBCASE("an expanded path another output has") {
        const Fixture fixture("expand-taken");
        fixture.Edit("asset_build.json", "\"items/{id}/item.json\"", "\"items/{id}.json\"");
        fixture.Edit(kDocumentPath, "\"id\": \"ammo\"", "\"id\": \"items\"");
        const Error error = Refusal(fixture);
        CHECK(error.code == ErrorCode::InvalidManifest);
        CHECK(error.detail == "items/items.item_db.json: outputs.item of the record items: items/items.json");
    }
}

TEST_CASE("AB-items: a record taken out of the database is taken out of the catalog and its file removed") {
    const Fixture fixture("remove");
    REQUIRE(Build(fixture.Request()).has_value());
    fixture.Edit(kDocumentPath, R"(
    { "id": "ammo", "name": "Ammo", "counter": "rds", "slots": ["pocket", "pack"], "stack": 60, "caliber": "nail", "ground_size": [0.2, 0.12, 0.15] },)", "");

    const auto checked = Check(fixture.Request());
    REQUIRE(checked.has_value());
    CHECK(checked->stale == std::vector<std::string>{"items/ammo/item.json"});
    CHECK(checked->staleEntries == std::vector<std::string>{"game.item.ammo"});
    CHECK(checked->different == std::vector<std::string>{"items/items.json"});
    CHECK(checked->recordOutdated);
    CHECK_FALSE(checked->UpToDate());

    const auto built = Build(fixture.Request());
    REQUIRE(built.has_value());
    CHECK(built->removed == std::vector<std::string>{"items/ammo/item.json"});
    CHECK(built->deregistered == std::vector<std::string>{"game.item.ammo"});
    CHECK(built->written == std::vector<std::string>{"items/items.json", "asset_catalog.json", "asset_build.outputs.json"});
    CHECK_FALSE(fs::exists(fixture.root / "items/ammo/item.json"));
    CHECK(Entry(fixture.Content(), "game.item.ammo") == nullptr);
    CHECK(Ids(fixture.Content()) == "game.character game.items game.item.gun game.item.bag ");
    CHECK(fixture.Record() == OutputRecord{{{"items/items.item_db.json", {kRecorded[0], kRecorded[1], kRecorded[3]}}}});
    REQUIRE(Check(fixture.Request()).has_value());
    CHECK(Check(fixture.Request())->UpToDate());
}

TEST_CASE("AB-items: what the catalog no longer has is only removed, and a file already gone only deregistered") {
    const Fixture fixture("remove-half");
    REQUIRE(Build(fixture.Request()).has_value());
    fixture.Edit(kDocumentPath, "\"id\": \"ammo\"", "\"id\": \"nails\"");
    std::vector<std::string> removed;
    std::vector<std::string> deregistered;
    SUBCASE("the entry taken out by hand") {
        fixture.Edit("asset_catalog.json", "    {\"id\": \"game.item.ammo\", \"type\": \"text\", \"path\": \"items/ammo/item.json\"},\n", "");
        removed = {"items/ammo/item.json"};
    }
    SUBCASE("the file removed by hand") {
        fs::remove(fixture.root / "items/ammo/item.json");
        deregistered = {"game.item.ammo"};
    }
    const auto built = Build(fixture.Request());
    REQUIRE(built.has_value());
    CHECK(built->removed == removed);
    CHECK(built->deregistered == deregistered);
    CHECK_FALSE(fs::exists(fixture.root / "items/ammo/item.json"));
    CHECK(Entry(fixture.Content(), "game.item.ammo") == nullptr);
    CHECK(Entry(fixture.Content(), "game.item.nails") != nullptr);
}

TEST_CASE("AB-items: a catalog an author changed is not changed for them: the removal is refused") {
    const Fixture fixture("remove-changed");
    REQUIRE(Build(fixture.Request()).has_value());
    fixture.Edit(kDocumentPath, "\"id\": \"ammo\"", "\"id\": \"nails\"");
    SUBCASE("the id at another path") {
        fixture.Edit("asset_catalog.json", "\"path\": \"items/ammo/item.json\"", "\"path\": \"items/ammo/other.json\"");
        WriteText(fixture.root / "items/ammo/other.json", "{}\n");
        const Error error = Refusal(fixture);
        CHECK(error.code == ErrorCode::CatalogMismatch);
        CHECK(error.message.find("the id is registered at another path") != std::string::npos);
    }
    SUBCASE("the path under another id") {
        fixture.Edit("asset_catalog.json", "\"id\": \"game.item.ammo\"", "\"id\": \"game.mine\"");
        const Error error = Refusal(fixture);
        CHECK(error.code == ErrorCode::CatalogMismatch);
        CHECK(error.message.find("the path is registered under another id") != std::string::npos);
    }
}

TEST_CASE("AB-items: a record that names a file the builder keeps does not have it removed") {
    const Fixture fixture("remove-kept");
    REQUIRE(Build(fixture.Request()).has_value());
    OutputRecord record = fixture.Record();
    // Files no catalog lists: the catalog has nothing to say about them, only the builder keeps them.
    SUBCASE("content.json") { record.builds[0].outputs.push_back({"game.item.old", "content.json"}); }
    SUBCASE("a source") { record.builds[0].outputs.push_back({"game.item.old", std::string(kDocumentPath)}); }
    WriteText(fixture.root / std::string(kOutputRecordName), OutputRecordText(record));
    CHECK(Refusal(fixture).code == ErrorCode::ReplacesKeptFile);
}

TEST_CASE("AB-items: a source the manifest no longer has loses its outputs when every build is made, not with --source") {
    const Fixture fixture("remove-source");
    AddSpare(fixture);
    REQUIRE(Build(fixture.Request()).has_value());
    REQUIRE(fs::exists(fixture.root / "spare/kit/item.json"));
    WriteText(fixture.root / "asset_build.json", std::string(kManifest));

    const auto one = Build(fixture.Request(std::string(kDocumentPath)));
    REQUIRE(one.has_value());
    CHECK(one->removed.empty());
    CHECK(fs::exists(fixture.root / "spare/kit/item.json"));
    REQUIRE(fixture.Record().builds.size() == 2);
    CHECK(fixture.Record().builds[1].source == "spare/spare.item_db.json");
    // What the record holds for it is still taken: no output of the build made may have it.
    fixture.Edit("asset_build.json", "\"game.items\"", "\"game.spare\"");
    const auto taken = Build(fixture.Request(std::string(kDocumentPath)));
    REQUIRE_FALSE(taken.has_value());
    CHECK(taken.error().code == ErrorCode::InvalidManifest);
    CHECK(taken.error().detail == "items/items.item_db.json: outputs.list: game.spare");
    fixture.Edit("asset_build.json", "\"game.spare\"", "\"game.items\"");

    const auto checked = Check(fixture.Request());
    REQUIRE(checked.has_value());
    CHECK(checked->stale == std::vector<std::string>{"spare/items.json", "spare/kit/item.json"});
    CHECK(checked->staleEntries == std::vector<std::string>{"game.spare", "game.spare.kit"});

    const auto every = Build(fixture.Request());
    REQUIRE(every.has_value());
    CHECK(every->removed == std::vector<std::string>{"spare/items.json", "spare/kit/item.json"});
    CHECK(every->deregistered == std::vector<std::string>{"game.spare", "game.spare.kit"});
    CHECK_FALSE(fs::exists(fixture.root / "spare/kit/item.json"));
    CHECK(Entry(fixture.Content(), "game.spare") == nullptr);
    CHECK(fixture.Record() == OutputRecord{{{"items/items.item_db.json", kRecorded}}});
}

TEST_CASE("AB-items: an output record the builder does not read refuses the build") {
    const Fixture fixture("record-bad");
    WriteText(fixture.root / std::string(kOutputRecordName), "{\"schema\": \"gyo.asset_build_outputs\", \"version\": 9, \"builds\": []}");
    const Error error = Refusal(fixture);
    CHECK(error.code == ErrorCode::InvalidManifest);
    CHECK(error.detail.find("asset_build.outputs.json: ") == 0);
}

TEST_CASE("AB-items: check names a missing output record") {
    const Fixture fixture("record-missing");
    REQUIRE(Build(fixture.Request()).has_value());
    fs::remove(fixture.root / std::string(kOutputRecordName));
    const auto checked = Check(fixture.Request());
    REQUIRE(checked.has_value());
    CHECK(checked->recordOutdated);
    CHECK(checked->stale.empty());
    CHECK_FALSE(checked->UpToDate());
}

TEST_CASE("AB-items: a manifest whose per-record id changes registers the files under the new ids, and nothing else") {
    const Fixture fixture("rename-id");
    REQUIRE(Build(fixture.Request()).has_value());
    fixture.Edit("asset_build.json", "\"game.item.{id}\"", "\"game.thing.{id}\"");
    const auto checked = Check(fixture.Request());
    REQUIRE(checked.has_value());
    CHECK(checked->stale.empty()); // the files are written again under the new ids, not removed
    CHECK(checked->staleEntries == std::vector<std::string>{"game.item.gun", "game.item.ammo", "game.item.bag"});
    const auto built = Build(fixture.Request());
    REQUIRE(built.has_value());
    CHECK(built->removed.empty());
    CHECK(built->deregistered == std::vector<std::string>{"game.item.gun", "game.item.ammo", "game.item.bag"});
    CHECK(built->registered == std::vector<std::string>{"game.thing.gun", "game.thing.ammo", "game.thing.bag"});
    CHECK(Ids(fixture.Content()) == "game.character game.items game.thing.gun game.thing.ammo game.thing.bag ");
    CHECK(ReadText(fixture.root / "items/gun/item.json") == kExpectedGun);
    REQUIRE(Check(fixture.Request()).has_value());
    CHECK(Check(fixture.Request())->UpToDate());
}

// The gun's entry in a second catalog, as an author may keep it, with what the author wrote on it, before another.
void AddItemCatalog(const Fixture& fixture, const std::string_view type) {
    WriteContent(fixture.root, {{"asset_catalog.json", std::string(kCatalog)},
                                {"item_catalog.json", R"({ "version": 1, "assets": [
                                     {"id": "game.item.gun", "type": ")" + std::string(type) + R"(", "path": "items/gun/item.json",
                                      "format": "json", "settings": {"note":1}, "author": "a"},
                                     {"id": "game.note", "type": "text", "path": "notes/note.json"}] })"}});
    WriteText(fixture.root / "items/gun/item.json", std::string(kExpectedGun));
    WriteText(fixture.root / "notes/note.json", "{}\n");
}

TEST_CASE("AB-items: a manifest whose per-record path changes moves the files and the entries, as they were written") {
    const Fixture fixture("rename-path");
    AddItemCatalog(fixture, "text");
    REQUIRE(Build(fixture.Request()).has_value());
    fixture.Edit("asset_build.json", "\"items/{id}/item.json\"", "\"items/{id}.json\"");
    const auto built = Build(fixture.Request());
    REQUIRE(built.has_value());
    CHECK(built->removed == std::vector<std::string>{"items/gun/item.json", "items/ammo/item.json", "items/bag/item.json"});
    CHECK(built->deregistered.empty());
    CHECK(built->registered == std::vector<std::string>{"game.item.gun", "game.item.ammo", "game.item.bag"});
    CHECK_FALSE(fs::exists(fixture.root / "items/gun/item.json"));
    CHECK(ReadText(fixture.root / "items/gun.json") == kExpectedGun);
    const Asset::Content content = fixture.Content();
    REQUIRE(content.catalogs.size() == 2);
    REQUIRE(content.catalogs[1].assets.size() == 2);
    const Asset::CatalogEntry& gun = content.catalogs[1].assets[0];
    CHECK(gun.id.Text() == "game.item.gun");
    CHECK(gun.path == "items/gun.json");
    CHECK(gun.format == std::optional<std::string>("json"));
    CHECK(gun.settings == std::optional<std::string>("{\"note\":1}"));
    CHECK(gun.extra == std::vector<Asset::PreservedMember>{{"author", "\"a\""}});
    CHECK(content.catalogs[1].assets[1].id.Text() == "game.note");
    CHECK(Ids(content) == "game.character game.items game.item.ammo game.item.bag game.item.gun game.note ");
    CHECK(Entry(content, "game.item.ammo")->path == "items/ammo.json");
    REQUIRE(Check(fixture.Request()).has_value());
    CHECK(Check(fixture.Request())->UpToDate());
}

TEST_CASE("AB-items: an entry whose type an author changed is refused whether its path moves or not") {
    const Fixture fixture("rename-path-type");
    AddItemCatalog(fixture, "text");
    REQUIRE(Build(fixture.Request()).has_value());
    fixture.Edit("item_catalog.json", "\"type\": \"text\", \"path\": \"items/gun/item.json\"",
                 "\"type\": \"blob\", \"path\": \"items/gun/item.json\"");
    SUBCASE("it stays") {}
    SUBCASE("it moves") { fixture.Edit("asset_build.json", "\"items/{id}/item.json\"", "\"items/{id}.json\""); }
    const Error error = Refusal(fixture);
    CHECK(error.code == ErrorCode::CatalogMismatch);
    CHECK(error.message.find("the id is registered as another type") != std::string::npos);
}

TEST_CASE("AB-items: an id moved to a build --source leaves out is refused; every build moves it") {
    const Fixture fixture("move-out-of-scope");
    AddSpare(fixture);
    REQUIRE(Build(fixture.Request()).has_value());
    // The gun's id now the spare build's list, and the item build's records under other ids.
    fixture.Edit("asset_build.json", "\"game.spare\", \"path\": \"spare/items.json\"", "\"game.item.gun\", \"path\": \"spare/gun.json\"");
    fixture.Edit("asset_build.json", "\"game.item.{id}\"", "\"game.thing.{id}\"");
    std::string gun = "items/gun/item.json";
    std::vector<std::string> removed{"spare/items.json"};
    SUBCASE("the gun's old path given to the new gun id") {}
    SUBCASE("the gun's old path left") {
        fixture.Edit("asset_build.json", "\"items/{id}/item.json\"", "\"items/{id}.json\"");
        gun = "items/gun.json";
        removed = {"items/gun/item.json", "items/ammo/item.json", "items/bag/item.json", "spare/items.json"};
    }
    const auto before = Snapshot(fixture.root);
    const auto one = Build(fixture.Request(std::string(kDocumentPath)));
    REQUIRE_FALSE(one.has_value());
    CHECK(one.error().code == ErrorCode::InvalidManifest);
    CHECK(one.error().detail == "asset_build.outputs.json: game.item.gun at items/gun/item.json; the manifest: at spare/gun.json");
    CHECK(Snapshot(fixture.root) == before);

    const auto every = Build(fixture.Request());
    REQUIRE(every.has_value());
    CHECK(every->registered == std::vector<std::string>{"game.item.gun", "game.thing.gun", "game.thing.ammo", "game.thing.bag"});
    CHECK(every->deregistered == std::vector<std::string>{"game.item.ammo", "game.item.bag", "game.spare"});
    CHECK(every->removed == removed);
    // The gun's entry moved, in its place; the new ids added after the entries there.
    CHECK(Ids(fixture.Content()) == "game.character game.items game.item.gun game.spare.kit game.thing.gun game.thing.ammo game.thing.bag ");
    CHECK(Entry(fixture.Content(), "game.item.gun")->path == "spare/gun.json");
    CHECK(Entry(fixture.Content(), "game.thing.gun")->path == gun);
    REQUIRE(Check(fixture.Request()).has_value());
    CHECK(Check(fixture.Request())->UpToDate());
}

TEST_CASE("AB-items: check names every per-record output stored under another spelling at once") {
    const Fixture fixture("case-records");
    WriteText(fixture.root / "items/gun/Item.json", "{}\n");
    WriteText(fixture.root / "items/ammo/Item.json", "{}\n");
    if (IgnoresCase(fixture.root)) {
        const auto checked = Check(fixture.Request());
        REQUIRE_FALSE(checked.has_value());
        CHECK(checked.error().code == ErrorCode::CaseMismatch);
        CHECK(checked.error().detail == "items/gun/item.json is stored as items/gun/Item.json\n"
                                        "items/ammo/item.json is stored as items/ammo/Item.json");
    } else {
        CHECK(Build(fixture.Request()).has_value()); // files of other names: the outputs are written anew
    }
}

TEST_CASE("AB-items: a file a converter reads that a build makes is refused: it would be read as the last run left it") {
    const Fixture fixture("reads-made");
    AddSpare(fixture);
    // The spare build's list made where the weapon table the item build reads is, under the table's id.
    fixture.Edit("asset_build.json", "\"game.spare\", \"path\": \"spare/items.json\"",
                 "\"game.weapons\", \"path\": \"weapons/weapons.json\"");
    fixture.Edit("asset_build.json", "\"spare/{id}/item.json\"", "\"weapons/{id}/item.json\"");
    const Error error = Refusal(fixture);
    CHECK(error.code == ErrorCode::InvalidManifest);
    CHECK(error.detail == "weapons/weapons.json is game.weapons");
}

TEST_CASE("AB-items: the record lists the sources by name: the manifest's order is the author's and changes nothing") {
    const Fixture fixture("record-order");
    AddSpare(fixture);
    REQUIRE(Build(fixture.Request()).has_value());
    // The spare build first in the manifest, and the other built alone, which keeps the spare one as recorded.
    fixture.Edit("asset_build.json", "," + std::string(kSpareBuild), "");
    fixture.Edit("asset_build.json", "\"builds\": [", "\"builds\": [" + std::string(kSpareBuild) + ",");
    REQUIRE(Build(fixture.Request(std::string(kDocumentPath))).has_value());
    REQUIRE(fixture.Record().builds.size() == 2);
    CHECK(fixture.Record().builds[0].source == "items/items.item_db.json");
    const auto checked = Check(fixture.Request());
    REQUIRE(checked.has_value());
    CHECK(checked->UpToDate());
}

TEST_CASE("AB-items: --source leaves another build's outputs as they are, its output made once moved too") {
    const Fixture fixture("scope");
    AddSpare(fixture);
    REQUIRE(Build(fixture.Request()).has_value());
    fixture.Edit("asset_build.json", "\"spare/items.json\"", "\"spare/list.json\"");
    const auto one = Build(fixture.Request(std::string(kDocumentPath)));
    REQUIRE(one.has_value());
    CHECK(one->removed.empty());
    CHECK(one->registered.empty());
    CHECK(fs::exists(fixture.root / "spare/items.json"));
    CHECK(Entry(fixture.Content(), "game.spare")->path == "spare/items.json");

    const auto every = Build(fixture.Request());
    REQUIRE(every.has_value());
    CHECK(every->removed == std::vector<std::string>{"spare/items.json"});
    CHECK(every->deregistered.empty());
    CHECK(every->registered == std::vector<std::string>{"game.spare"});
    CHECK_FALSE(fs::exists(fixture.root / "spare/items.json"));
    CHECK(Entry(fixture.Content(), "game.spare")->path == "spare/list.json");
}
