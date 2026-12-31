// AssetBuilder against object_fps_pvp's reading of items (asset-builder-items-declaration 5.8, AB-items IT-1, IT-3):
// the item editor's rewrite of five items made into the item table and item files the game reads as it does those items'
// own files, and every value of an item file AssetBuilder refuses, the game's readers refuse as well. Built only with
// object_fps_pvp (tests/asset_builder/CMakeLists.txt).
// The files are the game tests' own (tests/object_fps_pvp/data/content), not the shipped ones: those are their authors' to
// change. The database is the item editor's own fixture (PR #502, the same five items written as an item database), read
// where the item editor's tests keep it: what the item editor writes is what AssetBuilder is held to read.
#include "TestSupport.hpp"

#include "asset_builder/Build.hpp"

#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace asset_builder;
using namespace asset_builder_tests;

namespace {

namespace Game = object_fps_pvp::sim;
namespace fs = std::filesystem;

const fs::path kShipped = fs::path(GYO_ASSET_BUILDER_GAME_CONTENT);
const fs::path kItems = fs::path(GYO_ASSET_BUILDER_GAME_ITEMS);
const fs::path kDatabase = fs::path(GYO_ASSET_BUILDER_ITEM_DB);

constexpr std::string_view kManifest = R"({
  "schema": "gyo.asset_build",
  "version": 1,
  "builds": [
    {
      "source": "items/items.item_db.json",
      "outputs": {
        "list": { "id": "object_fps_pvp.items", "path": "items/items.json", "format": "object_fps_pvp.items", "version": 1 },
        "item": { "id": "object_fps_pvp.item.{id}", "path": "items/{id}/item.json", "format": "object_fps_pvp.item", "version": 6 }
      },
      "params": { "weapons": "weapons/weapons.json", "character": "characters/player/character.json" }
    }
  ]
}
)";

std::vector<std::string> ItemList(const std::string& text) {
    std::string error;
    const auto list = Game::ParseItemList(text, error);
    REQUIRE_MESSAGE(list.has_value(), error);
    return *list;
}

// A content root with the shipped weapon table, its weapon files and the shipped character, the database and the
// manifest.
struct Fixture final {
    fs::path root;

    explicit Fixture(const std::string& name) : root(WorkDirectory("item-alignment-" + name)) {
        WriteContent(root, {{"asset_catalog.json", "{\n  \"version\": 1,\n  \"assets\": []\n}\n"}});
        WriteText(root / "asset_build.json", std::string(kManifest));
        WriteText(root / "items/items.item_db.json", Lf(ReadText(kDatabase)));
        const std::string weapons = Lf(ReadText(kShipped / "weapons/weapons.json"));
        WriteText(root / "weapons/weapons.json", weapons);
        std::string error;
        const auto paths = Game::ParseWeaponList(weapons, error);
        REQUIRE_MESSAGE(paths.has_value(), error);
        for (const std::string& path : *paths) WriteText(root / "weapons" / path, Lf(ReadText(kShipped / "weapons" / path)));
        WriteText(root / "characters/player/character.json", Lf(ReadText(kShipped / "characters/player/character.json")));
    }

    [[nodiscard]] BuildRequest Request() const { return BuildRequest{Utf8(root), std::nullopt}; }
    void Edit(const std::string_view from, const std::string_view to) const {
        const fs::path path = root / "items/items.item_db.json";
        WriteText(path, Replaced(ReadText(path), from, to));
    }
};

std::string GameFile(const std::string& path) { return Lf(ReadText(kItems / path)); }

constexpr int kPackSlots = 18;

// pack_basic's container slots as the database writes them and as its file does.
std::string DatabaseContainer() {
    std::string text = "\"container\": [\n";
    for (int slot = 1; slot <= kPackSlots; ++slot) {
        text += "        {\n          \"name\": \"pack_" + std::to_string(slot) + "\",\n          \"kind\": \"pack\"\n        }";
        text += slot < kPackSlots ? ",\n" : "\n";
    }
    return text + "      ]";
}

std::string GameContainer() {
    std::string text = "\"container\": [\n";
    for (int slot = 1; slot <= kPackSlots; ++slot) {
        text += "    { \"name\": \"pack_" + std::to_string(slot) + "\", \"kind\": \"pack\" }";
        text += slot < kPackSlots ? ",\n" : "\n";
    }
    return text + "  ]";
}

bool GameReads(const std::string& text) {
    std::string error;
    return Game::ParseItem(text, error).has_value() && Game::ParseItemLook(text, error).has_value();
}

} // namespace

TEST_CASE("AB-items IT-1: the item database's outputs read as an item table in its order and as the items' own files do") {
    const Fixture fixture("example");
    const auto built = Build(fixture.Request());
    REQUIRE_MESSAGE(built.has_value(), (built ? std::string() : built.error().detail));

    const std::vector<std::string> ours = ItemList(ReadText(fixture.root / "items/items.json"));
    CHECK(ours == (std::vector<std::string>{"nailer_v2/item.json", "nail_ammo/item.json", "patchwood_ak/item.json", "rifle_ammo/item.json", "pack_basic/item.json"}));
    for (const std::string& path : ours) {
        CAPTURE(path);
        const std::string ourText = ReadText(fixture.root / "items" / path);
        const std::string fileText = GameFile(path);
        std::string error;
        const auto ourItem = Game::ParseItem(ourText, error);
        REQUIRE_MESSAGE(ourItem.has_value(), error);
        const auto fileItem = Game::ParseItem(fileText, error);
        REQUIRE_MESSAGE(fileItem.has_value(), error);
        CHECK(*ourItem == *fileItem);
        const auto ourLook = Game::ParseItemLook(ourText, error);
        REQUIRE_MESSAGE(ourLook.has_value(), error);
        const auto fileLook = Game::ParseItemLook(fileText, error);
        REQUIRE_MESSAGE(fileLook.has_value(), error);
        CHECK(*ourLook == *fileLook);
    }
}

TEST_CASE("AB-items IT-1: the longest id: the lines made from it are ones the game reads") {
    const Fixture fixture("longest");
    fixture.Edit("\"id\": \"nail_ammo\"", "\"id\": \"" + std::string(64, 'a') + "\"");
    fixture.Edit("\"name\": \"釘\",", "\"name\": \"釘\", \"description\": \"釘\",");
    const auto built = Build(fixture.Request());
    REQUIRE_MESSAGE(built.has_value(), (built ? std::string() : built.error().detail));
    std::size_t longest = 0;
    for (const std::string& path : ItemList(ReadText(fixture.root / "items/items.json"))) {
        CAPTURE(path);
        const std::string text = ReadText(fixture.root / "items" / path);
        CHECK(GameReads(text));
        if (text.find("item." + std::string(64, 'a') + ".description") != std::string::npos) ++longest;
    }
    CHECK(longest == 1);
}

TEST_CASE("AB-items IT-3: every value of an item file AssetBuilder refuses, the game's readers refuse as well") {
    // One value, as the database writes it and as an item file does.
    struct Rule final {
        std::string name;
        std::string inDatabase;
        std::string inDatabaseAs;
        std::string file;
        std::string inFile;
        std::string inFileAs;
    };
    const std::string id65(65, 'a');
    // The backpack's slots, as each file writes them.
    const std::string packInDatabase = "\"slots\": [\n        \"backpack\",\n        \"pocket\"\n      ]";
    const std::string packInFile = "\"slots\": [\"backpack\", \"pocket\"]";
    const std::vector<Rule> rules{
        {"id", "\"id\": \"nail_ammo\"", "\"id\": \"" + id65 + "\"", "nail_ammo/item.json", "\"id\": \"nail_ammo\"",
         "\"id\": \"" + id65 + "\""},
        {"name empty", "\"name\": \"釘\"", "\"name\": \"\"", "nail_ammo/item.json", "\"text\": \"釘\"", "\"text\": \"\""},
        {"name long", "\"name\": \"釘\"", "\"name\": \"" + std::string(129, 'n') + "\"", "nail_ammo/item.json", "\"text\": \"釘\"",
         "\"text\": \"" + std::string(129, 'n') + "\""},
        {"counter missing", "\"counter\": \"本\",", "", "nail_ammo/item.json", "\"counter\": { \"line\": \"item.nail_ammo.counter\", \"text\": \"本\" },", ""},
        {"counter empty", "\"counter\": \"本\"", "\"counter\": \"\"", "nail_ammo/item.json", "\"text\": \"本\"", "\"text\": \"\""},
        {"counter long", "\"counter\": \"本\"", "\"counter\": \"" + std::string(33, 'c') + "\"", "nail_ammo/item.json", "\"text\": \"本\"",
         "\"text\": \"" + std::string(33, 'c') + "\""},
        {"description empty", "\"name\": \"釘\",", "\"name\": \"釘\", \"description\": \"\",", "nail_ammo/item.json",
         "\"text\": \"釘\" },", "\"text\": \"釘\" }, \"description\": { \"line\": \"item.nail_ammo.description\", \"text\": \"\" },"},
        {"description long", "\"name\": \"釘\",", "\"name\": \"釘\", \"description\": \"" + std::string(1025, 'd') + "\",",
         "nail_ammo/item.json", "\"text\": \"釘\" },",
         "\"text\": \"釘\" }, \"description\": { \"line\": \"item.nail_ammo.description\", \"text\": \"" + std::string(1025, 'd') + "\" },"},
        {"no slot", packInDatabase, "\"slots\": []", "pack_basic/item.json",
         packInFile, "\"slots\": []"},
        {"slot long", packInDatabase, "\"slots\": [\"" + std::string(33, 'k') + "\"]",
         "pack_basic/item.json", packInFile, "\"slots\": [\"" + std::string(33, 'k') + "\"]"},
        {"stack zero", "\"stack\": 60,\n      \"caliber\": \"nail\"", "\"stack\": 0,\n      \"caliber\": \"nail\"", "nail_ammo/item.json",
         "\"stack\": 60", "\"stack\": 0"},
        {"stack large", "\"stack\": 60,\n      \"caliber\": \"nail\"", "\"stack\": 4294967296,\n      \"caliber\": \"nail\"",
         "nail_ammo/item.json", "\"stack\": 60", "\"stack\": 4294967296"},
        {"caliber empty", "\"caliber\": \"nail\"", "\"caliber\": \"\"", "nail_ammo/item.json", "\"caliber\": \"nail\"",
         "\"caliber\": \"\""},
        {"caliber long", "\"caliber\": \"nail\"", "\"caliber\": \"" + std::string(33, 'c') + "\"", "nail_ammo/item.json",
         "\"caliber\": \"nail\"", "\"caliber\": \"" + std::string(33, 'c') + "\""},
        {"ammo without stack", "\"stack\": 60,\n      \"caliber\": \"nail\"", "\"caliber\": \"nail\"", "nail_ammo/item.json",
         "\"stack\": 60, ", ""},
        {"weapon with stack", "\"weapon\": \"../weapons/nailer_v2/weapon.json\",", "\"weapon\": \"../weapons/nailer_v2/weapon.json\", \"stack\": 1,",
         "nailer_v2/item.json", "\"weapon\": \"nailer_v2/weapon.json\",", "\"weapon\": \"nailer_v2/weapon.json\", \"stack\": 1,"},
        {"container empty", DatabaseContainer(), "\"container\": []", "pack_basic/item.json", GameContainer(), "\"container\": []"},
        {"container with stack", packInDatabase + ",", "\"slots\": [\"backpack\"], \"stack\": 2,",
         "pack_basic/item.json", packInFile + ",", "\"slots\": [\"backpack\"], \"stack\": 2,"},
        {"container name twice", "\"name\": \"pack_2\"", "\"name\": \"pack_1\"", "pack_basic/item.json", "\"name\": \"pack_2\"",
         "\"name\": \"pack_1\""},
        {"container name long", "\"name\": \"pack_2\"", "\"name\": \"" + std::string(33, 'p') + "\"", "pack_basic/item.json",
         "\"name\": \"pack_2\"", "\"name\": \"" + std::string(33, 'p') + "\""},
        {"container kind empty", "\"name\": \"pack_2\",\n          \"kind\": \"pack\"", "\"name\": \"pack_2\",\n          \"kind\": \"\"",
         "pack_basic/item.json", "{ \"name\": \"pack_2\", \"kind\": \"pack\" }", "{ \"name\": \"pack_2\", \"kind\": \"\" }"},
        {"ground zero", "0.2,\n        0.12,\n        0.15\n      ],\n      \"color\": [\n        0.75",
         "0.2,\n        0,\n        0.15\n      ],\n      \"color\": [\n        0.75", "nail_ammo/item.json", "[0.2, 0.12, 0.15]",
         "[0.2, 0, 0.15]"},
        {"ground below a float", "0.2,\n        0.12,\n        0.15\n      ],\n      \"color\": [\n        0.75",
         "0.2,\n        1e-50,\n        0.15\n      ],\n      \"color\": [\n        0.75", "nail_ammo/item.json", "[0.2, 0.12, 0.15]",
         "[0.2, 1e-50, 0.15]"},
        {"ground above a float", "0.2,\n        0.12,\n        0.15\n      ],\n      \"color\": [\n        0.75",
         "0.2,\n        1e300,\n        0.15\n      ],\n      \"color\": [\n        0.75", "nail_ammo/item.json", "[0.2, 0.12, 0.15]",
         "[0.2, 1e300, 0.15]"},
    };
    for (const Rule& rule : rules) {
        CAPTURE(rule.name);
        const Fixture fixture("refused");
        fixture.Edit(rule.inDatabase, rule.inDatabaseAs);
        const auto built = Build(fixture.Request());
        REQUIRE_FALSE(built.has_value());
        CHECK(built.error().code == ErrorCode::GameRule);
        CHECK(GameReads(GameFile(rule.file)));
        CHECK_FALSE(GameReads(Replaced(GameFile(rule.file), rule.inFile, rule.inFileAs)));
    }

    // An item table with no item: the database may have none, the game's table may not.
    const Fixture fixture("none");
    WriteText(fixture.root / "items/items.item_db.json", R"({ "schema": "gyo.item_db", "version": 1, "items": [] })");
    const auto built = Build(fixture.Request());
    REQUIRE_FALSE(built.has_value());
    CHECK(built.error().code == ErrorCode::GameRule);
    std::string error;
    CHECK_FALSE(Game::ParseItemList(R"({ "version": 1, "items": [] })", error).has_value());
    // A weapon the weapon table does not list and a slot kind with no place are checked by the game's world as it loads
    // the items (PvpWorld.cpp LoadItems), not by a reader a test can call: ItemDbTests.cpp holds AssetBuilder's side.
}
