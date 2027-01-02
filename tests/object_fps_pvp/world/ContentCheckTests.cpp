// What the level editor is answered of files it has not saved yet (object_fps_pvp/world/ContentCheck.hpp; tools-level-objects
// declaration 4, judgments K-5 and K-6), on a copy of the shipped content. The files the two sides exchange are the
// contract's (tests/editor/contract), which the editor's tests read too. How the program ends is
// object_fps_pvp.check's to say.
#include <doctest/doctest.h>

#include "SceneFieldSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/ContentCheck.hpp"
#include "object_fps_pvp/world/Merchants.hpp"
#include "object_fps_pvp/world/NavSettings.hpp"
#include "object_fps_pvp/world/Props.hpp"

#include "engine/base/Sha256.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <optional>
#include <regex>
#include <span>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;

namespace {

namespace Json = GYO::Engine::Json;

constexpr const char* kScene = "scenes/checked.json";

// The content with one arena, whose scene is kScene: on the disk a scene without objects.
struct Checked final {
    ContentFolder folder;

    Checked() {
        std::string arena = ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / "maps" / "pvp_arena.json");
        const std::size_t member = arena.find("\"scene\":");
        REQUIRE(member != std::string::npos);
        arena.replace(member, arena.find(',', member) - member, std::string("\"scene\": \"") + kScene + "\"");
        folder.Arenas({{"pvp_arena.json", arena}});
        folder.Write(kScene, SceneOf(""));
    }
    [[nodiscard]] PW::ContentRead Read(const std::vector<PW::ReplacedFile>& replaced) const {
        return PW::CheckGameContent(folder.root.string(), PW::SceneKinds(), replaced);
    }
    // A shipped file with the first from in it as to.
    [[nodiscard]] PW::ReplacedFile With(const std::string& path, const std::string& from, const std::string& to) const {
        std::string text = ContentFolder::ReadText(folder.root / path);
        const std::size_t at = text.find(from);
        REQUIRE_MESSAGE(at != std::string::npos, path << " has no " << from);
        return {.path = path, .text = text.replace(at, from.size(), to)};
    }
};

std::string Extract(const std::uint32_t id, const std::string& size) {
    return ObjectOf(id, "extracts", R"({"at": [1, 0, 1], "yaw": 0, "color": [0.2, 0.8, 0.9], "size": )" + size + "}");
}
std::string Chest(const std::uint32_t id, const std::string& slots) {
    return ObjectOf(id, "chests", R"({"at": [1, 0, 1], "yaw": 0, "color": [0.2, 0.8, 0.9], "size": [1, 1, 1], "table": "gun_kit", "slots": )" + slots + "}");
}
std::string Point(const std::uint32_t id, const std::string& more, const std::string& content = R"("table": "training_supply")") {
    return ObjectOf(id, "pickups", R"({"at": [1, 0, 1], "yaw": 0, "content": {)" + content + "}" + more + "}");
}

using Paths = std::vector<std::string>;

// What an answer says of files, a line each: "path object member" of a problem, "path object < because" of one not read.
Paths Problems(const PW::ContentRead& read) {
    Paths said;
    for (const PW::ContentProblem& problem : read.problems) {
        said.push_back(problem.path + (problem.what.object ? " " + std::to_string(*problem.what.object) : "") + " " + problem.what.member);
    }
    return said;
}
Paths Unread(const PW::ContentRead& read) {
    Paths said;
    for (const PW::ContentUnread& one : read.unread) {
        said.push_back(one.path + (one.object ? " " + std::to_string(*one.object) : "") + " < " + one.because);
    }
    return said;
}
std::string Joined(const Paths& lines) {
    std::string all;
    for (const std::string& line : lines) all += line + "; ";
    return all;
}
void Same(const Paths& said, const Paths& expected, const std::string& what) {
    CHECK_MESSAGE(said == expected, "[pvp-check-data] " << what << ": " << Joined(said));
}

std::string Table(const std::string& id, const std::string& entry) {
    return R"({"version": 1, "id": ")" + id + R"(", "pools": [{"rolls": [1, 1], "entries": [{"weight": 1, )" + entry + "}]}]}";
}
constexpr const char* kLootIndex = "loot/loot.json";

std::string Spirit(const std::uint32_t id, const std::string& more, const std::string& spawn = "hooded_spirit") {
    return ObjectOf(id, "monsters", R"({"at": [5, 0, 4], "yaw": 0, "spawn": ")" + spawn + "\"" + more + "}");
}
// The spirit with the brain it is shipped with: the tests' own has none (data/content/README.md), and goes no route.
void Minded(const ContentFolder& folder) {
    folder.Write("spawns/hooded_spirit.json", R"({"version": 3, "id": "hooded_spirit", "character": "hooded_spirit", "brain": "stalker"})");
}
std::string Route(const std::vector<std::string>& points, const std::string& atEnd) {
    std::string all;
    for (const std::string& point : points) all += (all.empty() ? "" : ", ") + std::string(R"({"at": )") + point + "}";
    return R"(, "route": {"points": [)" + all + R"(], "at_end": ")" + atEnd + "\"}";
}

std::string Sha256(const std::string& text) { return GYO::Engine::Base::Sha256(std::as_bytes(std::span(text))); }

const std::string kArena = "maps/pvp_arena.json", kTerrain = "maps/pvp_arena/map.json", kSurface = "maps/pvp_arena/nav/medium/";
// (A boss fights in one.)
const std::string kBossArea = ObjectOf(1101, "areas", R"({"at": [5, 0, 4], "yaw": 0, "size": [8, 4, 8]})");
const std::string kSettings = "maps-src/pvp_arena.nav.json", kBodies = "maps-src/nav_bodies.json";

// (Nothing can be calculated round one yet.)
const std::string kProp = ObjectOf(1201, PW::kPropsKind, R"({"model": "object_fps_pvp.model.prop.crate", "at": [5, 0, 5], "yaw": 0})");
void PropModel(const ContentFolder& folder) {
    const std::string file = "props/models/crate.fbx";
    std::filesystem::create_directories((folder.root / file).parent_path());
    std::filesystem::copy_file(std::filesystem::path(PVP_CONTENT_ROOT) / file, folder.root / file);
}

// The bodies a surface can be calculated for, as they ship.
void Bodies(const ContentFolder& folder) {
    std::filesystem::create_directories(folder.root / "maps-src");
    folder.Write(kBodies, ContentFolder::ReadText(std::filesystem::path(PVP_MAPS_SOURCE) / "nav_bodies.json"));
}

void WithoutSurface(const ContentFolder& folder) {
    std::string arena = ContentFolder::ReadText(folder.root / kArena);
    const std::size_t nav = arena.find("\"nav\":");
    REQUIRE(nav != std::string::npos);
    folder.Write(kArena, arena.erase(nav, arena.find('\n', nav) - nav));
}

// The settings as the game makes them of the content on the disk; none: it makes none.
std::string Settings(const ContentFolder& folder) {
    const auto answer = PW::AskNavSettings(folder.root.string(), PW::SceneKinds(), kArena);
    REQUIRE(answer.has_value());
    return answer->settings;
}

// Calculated again from what is on the disk (but for the tile, which is the test's): the settings, and the index that names
// what it was made from.
void Calculated(const ContentFolder& folder) {
    folder.Write(kSettings, Settings(folder));
    const auto hash = [&](const std::string& path) { return Sha256(ContentFolder::ReadText(folder.root / path)); };
    folder.Write(kSurface + "nav.json", R"({"schema": "gyo.nav_mesh", "version": 3, "map_sha256": ")" + hash(kTerrain) + R"(", "settings_sha256": ")" +
                                            Sha256(hash(kSettings) + "\n" + hash(kBodies) + "\n") +
                                            R"(", "build_version": "test", "body": {"name": "medium", "radius": 0.5, "height": 2.0625, "max_step": 0.5},
        "unit": {"horizontal": 0.125, "vertical": 0.0625}, "tiles": [{"at": [0, 0], "file": "tiles/tile.json", "sha256": ")" +
                                            hash(kSurface + "tiles/tile.json") + R"(", "method": "test"}]})");
}

// The arena's surface as two rooms no way leads between: x 0.5 to 8 and 9 to 19.5. It is up to date.
void TwoRooms(const ContentFolder& folder) {
    const std::string tile = R"({"schema": "gyo.nav_tile", "version": 3, "at": [0, 0],
        "vertices": [[4, 0, 4], [64, 0, 4], [64, 0, 156], [4, 0, 156], [72, 0, 4], [156, 0, 4], [156, 0, 156], [72, 0, 156]],
        "polygons": [[0, 1, 2, 3], [4, 5, 6, 7]], "floors": [[0, 1, 2, 3], [4, 5, 6, 7]], "polygon_floors": [[0], [1]], "seams": []})";
    std::filesystem::create_directories(folder.root / (kSurface + "tiles"));
    folder.Write(kSurface + "tiles/tile.json", tile);
    folder.Write(kTerrain, "{}");
    Bodies(folder);
    // The shipped tile's place in the catalog is this one's.
    std::string catalog = ContentFolder::ReadText(folder.root / "asset_catalog.json");
    const std::size_t at = catalog.find("\"" + kSurface + "tiles/");
    REQUIRE(at != std::string::npos);
    folder.Write("asset_catalog.json", catalog.replace(at, catalog.find('"', at + 1) + 1 - at, "\"" + kSurface + "tiles/tile.json\""));
    Calculated(folder);
}

// What is said of where monsters can walk: a warning's member, its object and its words.
const std::string kChanged = "nav: マップが変わりました。モンスターが歩ける所は前のままです; ";
const std::string kNever = "nav: モンスターが歩ける所をまだ計算していません。モンスターはまっすぐ進み、壁で止まります; ";
const std::string kFitsNone = "spawn 701: このモンスターに合う大きさがありません。まっすぐ進み、壁で止まります; ";
std::string Warned(const PW::ContentRead& read) {
    CHECK_MESSAGE(read.content.has_value(), "[nr-warning] it is read: " << Joined(Problems(read)));
    std::string all;
    for (const PW::ContentProblem& one : read.warnings) {
        CHECK(one.path == kScene);
        REQUIRE((one.what.message && !one.what.message->en.empty()));
        all += one.what.member + (one.what.object ? " " + std::to_string(*one.what.object) : "") + ": " + one.what.message->ja + "; ";
    }
    return all;
}

} // namespace

TEST_CASE("world: check: every object of a scene that does not read is said, by its id and member, the first as ParseScene says it") {
    const Checked content;
    const std::string scene = SceneOf(Extract(601, "[1, 0, 1]") + ", " + Extract(602, "[1, 2, 1]") + ", " + Chest(801, "1") + ", " +
                                      Point(201, R"(, "respawn": {"seconds": 0})") + ", " + Point(202, R"(, "weight": 3)") + ", " +
                                      Point(203, R"(, "respawn": {"seconds": 1, "x": 2})") + ", " +
                                      ObjectOf(603, "extracts", R"({"at": [1, 0, 1], "yaw": 0, "color": [0.2, 0.8, 0.9]})") + ", " +
                                      Point(204, "", R"("item": "nail_ammo", "count": 4294967295)") + ", " +
                                      Point(205, "", R"("table": "training_supply", "count": 1)") + ", " +
                                      Point(206, "", R"("item": "nail_ammo", "count": 1, "table": "training_supply")") + ", " +
                                      ObjectOf(901, "ladders", "{}") + ", " + ObjectOf(0, "doors", "{}"));
    const PW::ContentRead read = content.Read({{kScene, scene}});
    CHECK_FALSE(read.content.has_value());
    CHECK_MESSAGE(read.checked == std::vector<std::string>{kScene}, "[pvp-check-checked] a scene with problems was checked");

    struct Said final {
        std::optional<std::uint32_t> object;
        std::string member;
        std::string detail;
        // Only a rule of several fields has words of its own.
        bool rule = false;
    };
    const std::vector<Said> expected{
        {601, "size", "object 0 (id 601): kind 'extracts': size is not three positive numbers"},
        {801, "slots", "object 2 (id 801): kind 'chests': table 'gun_kit' can give 2 items, the chest has 1 slots", true},
        {201, "respawn.seconds", "object 3 (id 201): kind 'pickups': respawn.seconds is not a finite positive number"},
        {202, "weight", "object 4 (id 202): kind 'pickups': a pickup point takes no 'weight'"},
        {203, "respawn.x", "object 5 (id 203): kind 'pickups': respawn takes no 'x'"},
        {603, "size", "object 6 (id 603): kind 'extracts': missing member size"},
        {204, "content.count", "object 7 (id 204): kind 'pickups': content: count is not from 1 to the item's stack", true},
        {205, "content.count", "object 8 (id 205): kind 'pickups': content.count goes with item, not with table"},
        {206, "content", "object 9 (id 206): kind 'pickups': content names 2 of item and table: exactly one"},
        {901, "", "object 10 (id 901): the game has no scene kind 'ladders'"},
        {std::nullopt, "", "object 11: id is not 1 to 99999"},
    };
    REQUIRE_MESSAGE(read.problems.size() == expected.size(), "[pvp-check-every-object] " << read.problems.size() << " problems");
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const PW::SceneProblem& what = read.problems[i].what;
        CHECK(read.problems[i].path == kScene);
        CHECK_MESSAGE(what.object == expected[i].object, "[pvp-check-every-object] " << expected[i].detail);
        CHECK_MESSAGE(what.member == expected[i].member, "[pvp-check-member] '" << what.member << "' of: " << expected[i].detail);
        CHECK_MESSAGE(what.detail == expected[i].detail, "[pvp-check-every-object] " << what.detail);
        CHECK_MESSAGE(what.message.has_value() == expected[i].rule, "[pvp-check-message] " << expected[i].detail);
    }
    CHECK_FALSE(read.problems[1].what.message->ja.empty());
    CHECK_FALSE(read.problems[1].what.message->en.empty());

    // Of two members it does not take, the one the words name.
    const auto two = content.Read({{kScene, SceneOf(Point(201, R"(, "weight": 3, "mass": 2)"))}}).problems;
    REQUIRE(two.size() == 1);
    CHECK_MESSAGE(two[0].what.detail.ends_with("a pickup point takes no '" + two[0].what.member + "'"),
                  "[pvp-check-member] '" << two[0].what.member << "' of: " << two[0].what.detail);

    const PW::ItemTables items{ShippedContent()->weapons, ShippedContent()->items};
    std::string error;
    CHECK_FALSE(PW::ParseScene(scene, PW::SceneKinds(), {.items = items, .loot = ShippedContent()->loot, .monsterSpawns = {}}, error).has_value());
    CHECK_MESSAGE(error == read.problems.front().what.detail, "[pvp-check-first] ParseScene: " << error);
    content.folder.Write(kScene, scene);
    CHECK_FALSE(PW::LoadGameContent(content.folder.root.string(), error).has_value());
    CHECK_MESSAGE(error.ends_with(std::string(kScene) + ": " + read.problems.front().what.detail), "[pvp-check-first] LoadGameContent: " << error);
}

TEST_CASE("world: check: what is wrong over the whole scene is said of its object, once every object reads; for two arenas of the scene once") {
    const Checked content;
    // A portal's shell that leads into no room.
    const std::string shell = ObjectOf(901, "portal_shells", R"({"at": [5, 0, 5], "yaw": 0, "size": [1.6, 2.7, 1.6], "opening": [0.9, 2.1],
        "color": [0.2, 0.3, 0.4], "to": 951})");
    const auto said = [&](const std::string& objects) { return content.Read({{kScene, SceneOf(objects)}}).problems; };
    const auto alone = said(shell);
    REQUIRE_MESSAGE(alone.size() == 1, "[pvp-check-link] " << alone.size() << " problems");
    CHECK_MESSAGE(alone[0].what.object == 901, "[pvp-check-link] the object");
    CHECK_MESSAGE(alone[0].what.detail == "object 0 (id 901): kind 'portal_shells': to 951 is no portal room of this scene", "[pvp-check-link] " << alone[0].what.detail);
    CHECK(alone[0].path == kScene);
    const auto behind = said(Extract(601, "0") + ", " + shell);
    REQUIRE_MESSAGE(behind.size() == 1, "[pvp-check-link] one that does not read may be the one named");
    CHECK(behind[0].what.object == 601);

    const std::string arena = ContentFolder::ReadText(content.folder.root / "maps" / "pvp_arena.json");
    std::string other = arena;
    const std::string id = "\"pvp_training_v1\"";
    REQUIRE(other.find(id) != std::string::npos);
    other.replace(other.find(id), id.size(), "\"other_arena\"");
    content.folder.Arenas({{"pvp_arena.json", arena}, {"other.json", other}});
    CHECK_MESSAGE(said(shell).size() == 1, "[pvp-check-link] once");
    const PW::ContentRead twice = content.Read({{kScene, SceneOf(Extract(601, "0"))}});
    CHECK_MESSAGE(twice.problems.size() == 1, "[pvp-check-two-arenas] an object that does not read: " << twice.problems.size());
    CHECK_MESSAGE(twice.checked.size() == 1, "[pvp-check-two-arenas] the scene was checked once");

    // Another scene's object of the same id is another object.
    std::string elsewhere = other;
    REQUIRE(elsewhere.find(kScene) != std::string::npos);
    elsewhere.replace(elsewhere.find(kScene), std::string(kScene).size(), "scenes/other.json");
    content.folder.Arenas({{"pvp_arena.json", arena}, {"other.json", elsewhere}});
    const auto both = content.Read({{kScene, SceneOf(shell)}, {"scenes/other.json", SceneOf(shell)}}).problems;
    CHECK_MESSAGE(both.size() == 2, "[pvp-check-link] each scene's: " << both.size());
    content.folder.Arenas({{"pvp_arena.json", arena}, {"other.json", other}});

    // The other arena goes on further: the room is far enough from the first alone. The scene is linked for each.
    const std::string apart = shell + ", " + ObjectOf(951, "portal_rooms", R"({"at": [10, 0, 226], "yaw": 3.14159265, "size": [16, 6, 16],
        "floor_color": [0.3, 0.3, 0.4], "wall_color": [0.3, 0.3, 0.4], "ceiling_color": [0.3, 0.3, 0.4]})");
    CHECK_MESSAGE(said(apart).empty(), "[pvp-check-two-arenas] far enough from both");
    const std::string depth = "\"depth\": 20";
    REQUIRE(other.find(depth) != std::string::npos);
    other.replace(other.find(depth), depth.size(), "\"depth\": 40");
    content.folder.Arenas({{"pvp_arena.json", arena}, {"other.json", other}});
    const auto close = said(apart);
    REQUIRE_MESSAGE(close.size() == 1, "[pvp-check-two-arenas] " << close.size() << " problems");
    CHECK_MESSAGE(close[0].what.object == 951, "[pvp-check-two-arenas] " << close[0].what.detail);
    content.folder.Write(kScene, SceneOf(apart));
    std::string error;
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(content.folder.root.string(), error).has_value(), "[pvp-check-two-arenas] played with a scene not linked");
    CHECK_MESSAGE(error.find("other.json: its scene") != std::string::npos, "[pvp-check-two-arenas] " << error);
}

TEST_CASE("world: check: the text given is read, not the file; a file that is no arena's scene is not taken") {
    const Checked content;
    CHECK(content.Read({}).problems.empty());
    CHECK_MESSAGE(content.Read({}).checked.empty(), "[pvp-check-checked] a scene nobody asked of");
    content.folder.Write(kScene, "broken");
    const PW::ContentRead good = content.Read({{kScene, SceneOf(Extract(601, "[1, 2, 1]"))}});
    CHECK_MESSAGE(good.problems.empty(), "[pvp-check-replaced] the file on the disk was read");
    REQUIRE(good.content.has_value());
    CHECK_MESSAGE(good.content->scenes[0].objects.size() == 1, "[pvp-check-replaced] the scene is not the one given");
    CHECK(good.checked == std::vector<std::string>{kScene});

    for (const std::string path : {"rules/base.json", "scenes.json", "scenes/more/inn.json", "scenes/inn.txt", "loot/inn.txt"}) {
        const PW::ContentRead other = content.Read({{path, SceneOf("")}});
        CHECK_MESSAGE(other.unknown == Paths{path}, "[pvp-check-not-scene] " << path);
    }
    // One of a kind, which nothing names yet, says so; the rest is read.
    for (const std::string path : {"scenes/safehouse_team.json", "loot/crate_inn.json", "weapons/inn/viewmodel/new.json"}) {
        const PW::ContentRead other = content.Read({{path, "{"}, {kScene, SceneOf("")}});
        CHECK_MESSAGE(other.unknown.empty(), "[pvp-check-unlisted] " << path);
        CHECK_MESSAGE(other.unlisted == Paths{path}, "[pvp-check-unlisted] " << path);
        CHECK_MESSAGE((other.problems.empty() && other.checked == Paths{kScene}), "[pvp-check-unlisted] beside " << path);
    }
}

TEST_CASE("world: check: the shipped files are right, the merchants, the quests and the monsters too; one not on the disk yet is read when a list given names it") {
    const Checked content;
    Paths all;
    std::vector<PW::ReplacedFile> given;
    for (const char* kind : {"maps", "weapons", "characters", "effects", "items", "loot", "merchants", "quests", "brains", "spawns", "expeditions", "audio", "controls"}) {
        for (const auto& file : std::filesystem::recursive_directory_iterator(content.folder.root / kind)) {
            const std::string name = file.path().filename().string();
            const bool isCharacter = name == "character.json" && std::string_view(kind) == "characters"; // a weapon's model has one too
            if (!isCharacter && name != "weapon.json" && name != "item.json" && name != "merchant.json" && name != "quest.json" && file.path().parent_path().filename() != kind) continue;
            if (file.path().extension() != ".json") continue;
            all.push_back(std::filesystem::relative(file.path(), content.folder.root).generic_string());
            given.push_back({all.back(), ContentFolder::ReadText(file.path())});
        }
    }
    REQUIRE(all.size() > 15);
    PW::ContentRead read = content.Read(given);
    Same(Problems(read), {}, "the shipped files");
    // Of two files with one line id the later is wrong, and the editor takes the order of the description's records for the
    // order they are read in.
    Paths indexes;
    const auto description = Json::Parse(ContentFolder::ReadText(PVP_DESCRIPTION));
    REQUIRE(description.has_value());
    const auto records = description.value().Root().AsObject().value().Find("records")->AsArray().value();
    for (const auto record : records) {
        const auto files = record.AsObject().value().Find("files")->AsObject().value();
        if (const auto index = files.Find("index")) indexes.emplace_back(index->AsString().value());
    }
    Paths readIndexes;
    std::ranges::copy_if(read.checked, std::back_inserter(readIndexes), [&](const std::string& path) { return std::ranges::find(indexes, path) != indexes.end(); });
    Same(readIndexes, indexes, "the lists are read in the records' order");
    std::ranges::sort(read.checked);
    std::ranges::sort(all);
    Same(read.checked, all, "the shipped files are checked");

    const PW::ReplacedFile index = content.With(kLootIndex, "\"crate_weapon.json\"", "\"crate_weapon.json\", \"crate_inn.json\"");
    const PW::ContentRead fresh = content.Read({index, {"loot/crate_inn.json", Table("crate_inn", R"("table": "gun_kit")")},
                                                {kScene, SceneOf(Point(201, "", R"("table": "crate_inn")"))}});
    Same(Problems(fresh), {std::string(kScene) + " 201 content.table"}, "a new table is known to the scene: it gives two items");
    Same(fresh.checked, {kLootIndex, "loot/crate_inn.json", kScene}, "a new table");

    const PW::ContentRead gone = content.Read({index});
    Same(Problems(gone), {"loot/loot.json tables[6]"}, "a list names a file that is not there");
    CHECK_MESSAGE(gone.problems[0].what.detail.starts_with("loot/crate_inn.json: "), "[pvp-check-data] " << gone.problems[0].what.detail);
    CHECK_FALSE_MESSAGE(gone.problems[0].what.detail.starts_with("loot/crate_inn.json: " + content.folder.root.string()), "[pvp-check-data] its path twice");
    Same(gone.checked, {kLootIndex}, "the list was checked");
}

TEST_CASE("world: check: a map is checked as the data is, once the players' size is known; what is wrong with it is said at its member") {
    const Checked content;
    constexpr const char* kMap = "maps/pvp_arena.json";
    const auto map = [&](const std::string& from, const std::string& to) { return content.With(kMap, from, to); };
    // The shipped map's own ambience, if its author gave it one, is taken out first: a member cannot be there twice.
    const auto sounding = [&](const std::string& ambience) {
        PW::ReplacedFile file = map("\"version\": 5", "\"version\": 5");
        file.text = std::regex_replace(file.text, std::regex(R"re(,\s*"ambience":\s*\{[^}]*\})re"), "");
        file.text.insert(file.text.find("\"version\": 5") + std::string_view("\"version\": 5").size(), R"(, "ambience": )" + ambience);
        return file;
    };

    const PW::ContentRead good = content.Read({sounding(R"({"clip": "wind", "volume": 0.5})")});
    Same(Problems(good), {}, "a map that sounds");
    Same(good.checked, {kMap}, "a map that sounds");
    REQUIRE(good.content.has_value());
    REQUIRE_MESSAGE(good.content->arenas[0].ambience.has_value(), "[pvp-check-map] the map on the disk was read");
    CHECK(good.content->arenas[0].ambience->clip == "wind");

    struct Wrong final {
        PW::ReplacedFile file;
        std::string member;
    };
    const std::vector<Wrong> wrongs{{sounding(R"({"clip": "wind", "volume": 5})"), "ambience.volume"},
                                    {map("\"width\": 20", "\"width\": 0"), "width"},
                                    {map("[5, 0, 12]", "[5, 0, 21]"), "spawns[1]"},
                                    {map("[5, 0, 12]", "[0.1, 0, 12]"), "spawns[1]"}}; // too near for the players' body
    for (const auto& [file, member] : wrongs) {
        const PW::ContentRead read = content.Read({file, {kScene, SceneOf("")}});
        Same(Problems(read), {std::string(kMap) + " " + member}, member);
        Same(read.checked, {kMap}, member);
        Same(Unread(read), {std::string(kScene) + " < " + kMap}, member);
    }

    // It is not right yet when what comes before the players' size is wrong.
    const PW::ReplacedFile weapon = content.With("weapons/patchwood_ak/weapon.json", "\"version\": 3", "\"version\": 1");
    const PW::ContentRead behind = content.Read({map("\"width\": 20", "\"width\": 21"), weapon});
    Same(behind.checked, {weapon.path}, "a map behind a weapon");
    Same(Unread(behind), {std::string(kMap) + " < " + weapon.path}, "a map behind a weapon");

    const PW::ContentRead gone = content.Read({{"maps/arenas.json", R"({"version": 1, "arenas": ["pvp_arena.json", "inn.json"]})"}});
    Same(Problems(gone), {"maps/arenas.json arenas[1]"}, "a map that is not there");
}

TEST_CASE("world: check: an expedition is checked after all it names; two of one id are said, of the maps too") {
    const Checked content;
    constexpr const char* kTrip = "expeditions/pvp_training_v1.json";
    constexpr const char* kTrips = "expeditions/expeditions.json";
    const PW::ReplacedFile again = content.With(kTrip, "\"leave\"", "\"first\"");

    const PW::ContentRead good = content.Read({again});
    Same(Problems(good), {}, "an expedition");
    Same(good.checked, {kTrip}, "an expedition");
    REQUIRE(good.content.has_value());
    CHECK_MESSAGE(good.content->expeditions[0].afterLast == PW::AfterLast::First, "[pvp-check-expedition] the one on the disk was read");

    const PW::ContentRead nowhere = content.Read({content.With(kTrip, "\"training\"", "\"no_stage\"")});
    Same(Problems(nowhere), {std::string(kTrip) + " legs[0].stage"}, "a stage that is not there");
    CHECK(nowhere.problems[0].what.detail == "legs[0].stage: no installed stage has the id 'no_stage'");
    Same(nowhere.checked, {kTrip}, "a stage that is not there");

    // A scene that is wrong stops nothing; a weapon does.
    const PW::ContentRead beside = content.Read({again, {kScene, SceneOf(Extract(601, "0"))}});
    Same(Problems(beside), {std::string(kScene) + " 601 size"}, "beside a scene");
    Same(beside.checked, {kScene, kTrip}, "beside a scene");
    const PW::ReplacedFile weapon = content.With("weapons/patchwood_ak/weapon.json", "\"version\": 3", "\"version\": 1");
    Same(Unread(content.Read({again, weapon})), {std::string(kTrip) + " < " + weapon.path}, "behind a weapon");
    CHECK_MESSAGE(content.Read({{"expeditions/inn.json", "{"}}).unlisted == Paths{"expeditions/inn.json"}, "[pvp-check-unlisted]");

    // Each says its own.
    const std::string whole = content.With(kTrip, "\"id\": \"pvp_training_v1\"", "\"id\": \"inn\"").text;
    const PW::ContentRead both = content.Read({content.With(kTrips, "\"pvp_training_v1.json\"", "\"pvp_training_v1.json\", \"far.json\", \"inn.json\""),
                                               content.With(kTrip, "{\"leave\": true}", R"({"leg": 2})"), {"expeditions/far.json", "{"}, {"expeditions/inn.json", whole}});
    Same(Problems(both), {std::string(kTrip) + " after_failure.leg", "expeditions/far.json "}, "two that are wrong");
    Same(both.checked, {kTrips, kTrip, "expeditions/far.json", "expeditions/inn.json"}, "two that are wrong");

    const auto twice = [&](const std::string& index, const std::string& one, const std::string& other) {
        const PW::ContentRead read = content.Read({content.With(index, "\"" + one.substr(one.rfind('/') + 1) + "\"", "\"" + one.substr(one.rfind('/') + 1) + "\", \"inn.json\""),
                                                   {other, ContentFolder::ReadText(content.folder.root / one)}});
        Same(Problems(read), {other + " id"}, "two of one id");
        CHECK(read.problems[0].what.message.has_value());
    };
    twice(kTrips, kTrip, "expeditions/inn.json");
    twice("maps/arenas.json", "maps/pvp_arena.json", "maps/inn.json");
    Same(Problems(content.Read({content.With(kTrips, "\"pvp_training_v1.json\"", "\"pvp_training_v1.json\", \"gone.json\"")})),
         {std::string(kTrips) + " expeditions[1]"}, "one that is not there");

    // None waits for the one before it: two that are wrong are both said, each at its own field, and one that is right is read.
    const PW::ReplacedFile listed = content.With(kTrips, "\"pvp_training_v1.json\"", "\"pvp_training_v1.json\", \"inn.json\"");
    const PW::ReplacedFile nobody = content.With(kTrip, "\"training\"", "\"no_stage\"");
    const std::string id = "\"id\": \"pvp_training_v1\"";
    const PW::ReplacedFile wrong{"expeditions/inn.json", std::string(nobody.text).replace(nobody.text.find(id), id.size(), "\"id\": \"inn\"")};
    const PW::ContentRead each = content.Read({listed, nobody, wrong});
    Same(Problems(each), {std::string(kTrip) + " legs[0].stage", "expeditions/inn.json legs[0].stage"}, "a wrong one after a wrong one");
    const PW::ContentRead after = content.Read({listed, nobody, {"expeditions/inn.json", whole}});
    Same(Problems(after), {std::string(kTrip) + " legs[0].stage"}, "a right one after a wrong one");
    for (const PW::ContentRead* read : {&each, &after}) {
        Same(read->checked, {kTrips, kTrip, "expeditions/inn.json"}, "after a wrong one");
        Same(Unread(*read), {}, "after a wrong one");
    }

    // The rules are read before it, and are not all of one file.
    constexpr const char* kStage = "stages/training.json";
    content.folder.Write(kStage, content.With(kStage, "\"entry\": \"rules/entry_empty.json\",", "").text);
    const PW::ContentRead ruleless = content.Read({again});
    Same(Problems(ruleless), {std::string(kStage) + " "}, "a stage without a rule");
    Same(Unread(ruleless), {std::string(kTrip) + " < " + kStage}, "a stage without a rule");
}

TEST_CASE("world: check: a leg nobody can finish is a warning at its map, and the content is read all the same") {
    const Checked content;
    constexpr const char* kTrip = "expeditions/pvp_training_v1.json";
    const std::string gate = ObjectOf(501, "deploy", R"({"at": [9, 0, 7], "yaw": 0, "size": [0.2, 2.2, 1.4], "color": [0.2, 0.6, 0.3]})");
    // The one arena on each of the stages; what its scene has.
    const auto warned = [&](const Paths& stages, const std::string& afterLast, const std::string& objects) {
        std::string legs;
        for (const std::string& stage : stages) legs += (legs.empty() ? "" : ", ") + (R"({"arena": "pvp_training_v1", "stage": ")" + stage + "\"}");
        PW::ContentRead read = content.Read({{kTrip, R"({"version": 5, "id": "pvp_training_v1", "name": "", "legs": [)" + legs + R"(], "after_last": ")" + afterLast +
                                                         R"(", "after_failure": {"leave": true}})"},
                                             {kScene, SceneOf(objects)}});
        CHECK_MESSAGE((read.content.has_value() && read.problems.empty()), "[pvp-exp-warning] it is read: " << Joined(Problems(read)));
        Paths said;
        for (const PW::ContentProblem& one : read.warnings) {
            if (one.path == kScene) continue; // the arena's surface was not calculated from this scene
            CHECK_MESSAGE((one.path == kTrip && !one.what.object), "[pvp-exp-warning] of the expedition");
            CHECK_MESSAGE(one.what.message.has_value(), "[pvp-exp-warning] in words");
            const std::string& why = one.what.detail;
            said.push_back(one.what.member + (why.ends_with("it can only end in failure") ? " fails" : why.ends_with("nobody can go on") ? " stays" : why));
        }
        return said;
    };
    const auto same = [](const Paths& said, const Paths& expected) { CHECK_MESSAGE(said == expected, "[pvp-exp-warning] " << Joined(said)); };
    same(warned({"field"}, "leave", ""), {}); // left by the menu, and nothing comes after it
    same(warned({"field"}, "first", ""), {"legs[0].arena stays"});
    same(warned({"field", "field"}, "leave", ""), {"legs[0].arena stays"});
    same(warned({"field", "field"}, "first", ""), {"legs[0].arena stays", "legs[1].arena stays"});
    same(warned({"raid"}, "leave", ""), {"legs[0].arena fails"});
    same(warned({"field", "raid"}, "first", Extract(601, "[1, 2, 1]")), {});
    same(warned({"field", "raid"}, "first", gate), {});

    // By what the rules are, not by their name; a limit of time is enough.
    content.folder.Write("stages/raid.json", content.With("stages/raid.json", "\"id\": \"raid\"", "\"id\": \"dusk\"").text);
    same(warned({"dusk"}, "leave", ""), {"legs[0].arena fails"});
    content.folder.Write("stages/raid.json", content.With("stages/raid.json", "rules/death_raid.json", "rules/death_rules.json").text);
    same(warned({"dusk"}, "leave", ""), {"legs[0].arena fails"});

    // A map without a scene has neither.
    std::string bare = ContentFolder::ReadText(content.folder.root / "maps/pvp_arena.json");
    const std::size_t scene = bare.find("\"scene\":");
    REQUIRE(scene != std::string::npos);
    content.folder.Write("maps/pvp_arena.json", bare.erase(scene, bare.find(',', scene) + 1 - scene));
    const PW::ContentRead sceneless = content.Read({content.With(kTrip, "\"leave\"", "\"first\"")});
    REQUIRE_MESSAGE(sceneless.warnings.size() == 1U, "[pvp-exp-warning] a map without a scene: " << Joined(Problems(sceneless)));
    CHECK_MESSAGE((sceneless.warnings[0].path == kTrip && sceneless.warnings[0].what.member == "legs[0].arena"), "[pvp-exp-warning] " << sceneless.warnings[0].error);

    // Those the tests play are all right.
    const PW::ContentRead played = PW::CheckGameContent(PVP_CONTENT_ROOT, PW::SceneKinds(), {});
    REQUIRE_MESSAGE(played.content.has_value(), "[pvp-exp-warning] " << Joined(Problems(played)));
    for (const PW::ContentProblem& one : played.warnings) {
        CHECK_FALSE_MESSAGE(one.path.starts_with("expeditions/"), "[pvp-exp-warning] " << one.error);
    }
}

TEST_CASE("world: check: what is wrong with the sounds or the controls is said at its field, in words; it stops no other file, and none stops it") {
    const Checked content;
    constexpr const char* kSounds = "audio/sfx.json";
    constexpr const char* kControls = "controls/controls.json";
    const auto sounds = [](const std::string& more) { return PW::ReplacedFile{kSounds, R"({"version": 7)" + more + "}"}; };
    const auto controls = [](const std::string& holster, const std::string& shown) {
        return PW::ReplacedFile{kControls, R"({"version": 2, "holster_hold_seconds": )" + holster + R"(, "pick_up_hold_seconds": 0.4, "pick_up_shown_after_seconds": )" +
                                               shown + R"(, "pick_up_answer_seconds": 1, "pick_up_result_seconds": 1})"};
    };
    const std::string cue = R"(, "cues": {"footstep": {"clip": "a", "volume": 1, "group": "effects"}})";

    // One not saved is what is read, and one with less in it is right.
    const PW::ContentRead good = content.Read({sounds(""), controls("2", "0.1")});
    Same(Problems(good), {}, "the sounds and the controls as they are given");
    Same(good.checked, {kSounds, kControls}, "the sounds and the controls as they are given");

    struct Wrong final {
        PW::ReplacedFile file;
        std::string member;
    };
    const std::vector<Wrong> wrong{
        {sounds(R"(, "groups": {"effects": 1.5})"), "groups.effects"},
        {sounds(R"(, "groups": {"music": 1, "effects": 1})"), "groups.music"},
        {sounds(R"(, "cues": {"footstep": {"clip": "a", "volume": 9, "group": "effects"}})"), "cues.footstep.volume"},
        {sounds(R"(, "cues": {"footstep": {"clip": "a", "volume": 1, "group": "music"}})"), "cues.footstep.group"},
        {sounds(R"(, "cues": {"footstep": {"clip": "", "volume": 1, "group": "effects"}})"), "cues.footstep.clip"},
        {sounds(R"(, "cues": {"footstep": {"clip": "a", "group": "effects"}})"), "cues.footstep.volume"},
        {sounds(R"(, "footsteps": {"stride_distance": 0, "teleport_distance": 2})"), "footsteps.stride_distance"},
        {controls("0", "0.1"), "holster_hold_seconds"},
        {controls("0.4", "0.4"), "pick_up_shown_after_seconds"},
    };
    const PW::ReplacedFile kit = content.With("loot/nailer_kit.json", "[4, 12]", "[4, 13]");
    const PW::ReplacedFile gun{"weapons/nailer_v2/weapon.json", "{}"};
    for (const Wrong& one : wrong) {
        const PW::ContentRead read = content.Read({one.file});
        Same(Problems(read), {one.file.path + " " + one.member}, one.file.text);
        Same(Unread(read), {}, one.file.text);
        const auto& message = read.problems.front().what.message;
        // What a range of the description tells the editor says in its own words; a rule between two fields only the game knows.
        if (one.member == "pick_up_shown_after_seconds") {
            REQUIRE_MESSAGE(message.has_value(), "[pvp-check-client-words]");
            CHECK_MESSAGE((!message->ja.empty() && !message->en.empty() && message->ja != message->en), "[pvp-check-client-words]");
        }
        // Beside it a table that is wrong is said as well, and behind a weapon that stops the reading so is this one.
        Same(Problems(content.Read({one.file, kit})), {"loot/nailer_kit.json pools[0].entries[0].rounds", one.file.path + " " + one.member}, "with a table");
        const Paths both = Problems(content.Read({one.file, gun}));
        CHECK_MESSAGE((both.size() == 2U && both.back() == one.file.path + " " + one.member), "[pvp-check-client-apart] " << Joined(both));
    }
    Same(Problems(content.Read({sounds(cue + R"(, "groups": {"effects": 2})"), controls("0", "0.1")})), {std::string(kSounds) + " groups.effects", std::string(kControls) + " holster_hold_seconds"},
         "both");

    std::filesystem::remove(content.folder.root / kSounds);
    std::filesystem::remove(content.folder.root / kControls);
    Same(Problems(content.Read({})), {std::string(kSounds) + " ", std::string(kControls) + " "}, "neither is there");
    Same(Problems(content.Read({sounds(""), controls("0.4", "0.1")})), {}, "they are only given");
}

TEST_CASE("world: check: each loot table and merchant that is wrong is said, once; what needs it is not read to its end, for the file that is wrong") {
    const Checked content;
    const PW::ReplacedFile kit = content.With("loot/nailer_kit.json", "[4, 12]", "[4, 13]");
    const PW::ReplacedFile training = content.With("loot/training_supply.json", "\"weight\": 30", "\"weight\": 0");
    const PW::ReplacedFile merchant = content.With("merchants/outfitter/merchant.json", "\"count\": 60", "\"count\": 61");
    const std::string objects = Chest(801, "9") + ", " + Point(201, "") + ", " + Point(202, "", R"("table": "no_such")") + ", " +
                                Point(203, "", R"("item": "pack_basic")");
    const PW::ContentRead read = content.Read({{kScene, SceneOf(objects)}, kit, training, merchant});
    Same(Problems(read), {"loot/training_supply.json pools[0].entries[0].weight", "loot/nailer_kit.json pools[0].entries[0].rounds",
                          "merchants/outfitter/merchant.json offers[0].items[1].count", std::string(kScene) + " 202 content.table"}, "each kind");
    // gun_kit names nailer_kit, and the crates and the monster's gun_kit: the wrong one is said, not the one between.
    Same(Unread(read), {"loot/gun_kit.json < loot/nailer_kit.json", "loot/crate_common.json < loot/nailer_kit.json",
                        "loot/crate_weapon.json < loot/nailer_kit.json", "loot/monster_small.json < loot/nailer_kit.json", std::string(kScene) + " 801 < loot/nailer_kit.json",
                        std::string(kScene) + " 201 < loot/training_supply.json"}, "what needs a table");
    Same(read.checked, {"loot/training_supply.json", "loot/nailer_kit.json", "merchants/outfitter/merchant.json"}, "a scene with an object not read is not checked");

    // The id of a table that is not even JSON is not known: any name nobody has may be its.
    const PW::ContentRead broken = content.Read({{training.path, "{"}, {kScene, SceneOf(Point(201, "") + ", " + Point(202, "", R"("table": "no_such")"))}});
    Same(Problems(broken), {"loot/training_supply.json "}, "a table that is no file");
    Same(Unread(broken), {std::string(kScene) + " 201 < loot/training_supply.json", std::string(kScene) + " 202 < loot/training_supply.json"}, "an unknown id");
    // The file whose id it is goes before one that comes earlier and has none.
    const PW::ContentRead both = content.Read({{training.path, "{"}, kit});
    Same(Unread(both), {"loot/gun_kit.json < loot/nailer_kit.json", "loot/crate_common.json < loot/nailer_kit.json", "loot/crate_weapon.json < loot/nailer_kit.json",
                        "loot/monster_small.json < loot/nailer_kit.json"},
         "two that are wrong");

    // A table named twice by the list waits once.
    const PW::ReplacedFile again = content.With(kLootIndex, "\"gun_kit.json\"", "\"gun_kit.json\", \"gun_kit.json\"");
    Same(Unread(content.Read({again, kit})), {"loot/gun_kit.json < loot/nailer_kit.json", "loot/crate_common.json < loot/nailer_kit.json",
                                              "loot/crate_weapon.json < loot/nailer_kit.json", "loot/monster_small.json < loot/nailer_kit.json"}, "a table on the list twice");

    // The lists themselves: nobody knows what is on them.
    const PW::ContentRead lists = content.Read({{kLootIndex, "{}"}, {"merchants/merchants.json", "{}"}, kit, merchant, {kScene, SceneOf(Point(201, ""))}});
    Same(Problems(lists), {"loot/loot.json ", "merchants/merchants.json "}, "the lists");
    Same(Unread(lists), {std::string(kScene) + " 201 < loot/loot.json", "loot/nailer_kit.json < loot/loot.json",
                         "merchants/outfitter/merchant.json < merchants/merchants.json"}, "what the lists name");
    Same(lists.checked, {kLootIndex, "merchants/merchants.json"}, "the lists were checked");
}

TEST_CASE("world: check: a monster's spawn whose loot table is wrong waits for it, and its points in a scene too; the rest is read") {
    const Checked content;
    const auto leaves = [](const std::string& table) {
        return R"({"version": 3, "id": "leaver", "character": "hooded_spirit", "loot": {"table": ")" + table + R"(", "to": "ground", "seconds": 5}})";
    };
    content.folder.Write("spawns/leaver.json", leaves("gun_kit"));
    content.folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["leaver.json", "hooded_spirit.json"]})");
    const auto monster = [](const std::uint32_t id, const std::string& spawn) {
        return ObjectOf(id, "monsters", R"({"at": [1, 0, 1], "yaw": 0, "spawn": ")" + spawn + "\"}");
    };
    const PW::ReplacedFile scene{kScene, SceneOf(monster(701, "leaver") + ", " + monster(702, "hooded_spirit") + ", " + Extract(601, "0"))};
    const PW::ReplacedFile kit = content.With("loot/nailer_kit.json", "[4, 12]", "[4, 13]");

    const PW::ContentRead right = content.Read({scene});
    Same(Problems(right), {std::string(kScene) + " 601 size"}, "with the tables right only the scene's own");
    Same(Unread(right), {}, "with the tables right nothing waits");

    // gun_kit names nailer_kit: the wrong one is said. What comes after the spawn is read: the other spawn, the scene.
    const PW::ContentRead read = content.Read({scene, kit});
    Same(Problems(read), {"loot/nailer_kit.json pools[0].entries[0].rounds", std::string(kScene) + " 601 size"}, "a spawn is not wrong for its table");
    const std::string because = " < loot/nailer_kit.json";
    const Paths waits{"spawns/leaver.json" + because, std::string(kScene) + " 701" + because};
    Paths said = Unread(read);
    std::erase_if(said, [](const std::string& line) { return line.starts_with("loot/"); });
    Same(said, waits, "the spawn and its point, not the other's");
    Same(read.checked, {kit.path}, "a scene with a point that waits is not checked");

    // The list of tables itself: any table's name may be on it.
    const PW::ContentRead list = content.Read({scene, {kLootIndex, "{}"}});
    Same(Problems(list), {"loot/loot.json ", std::string(kScene) + " 601 size"}, "the list of tables");
    Same(Unread(list), {"spawns/leaver.json < loot/loot.json", std::string(kScene) + " 701 < loot/loot.json"}, "what the list keeps waiting");

    // A name nobody has is wrong beside a spawn that waits: the one that waits has another.
    const PW::ContentRead other = content.Read({{kScene, SceneOf(monster(703, "no_such"))}, kit});
    Same(Problems(other), {kit.path + " pools[0].entries[0].rounds", std::string(kScene) + " 703 spawn"}, "a monster nobody has");

    // The game does not play it, and says the table.
    std::string error;
    const std::string shipped = ContentFolder::ReadText(content.folder.root / kit.path);
    content.folder.Write(kit.path, kit.text);
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(content.folder.root.string(), error).has_value(), "[pvp-check-data] played with a table that is wrong");
    CHECK_MESSAGE(error.find(kit.path + ": ") != std::string::npos, "[pvp-check-data] " << error);
    content.folder.Write(kit.path, shipped);

    // A spawn's file that is given is read, whether or not the one on the disk waits.
    const PW::ReplacedFile empty{"spawns/leaver.json", "{}"};
    Same(Problems(content.Read({empty})), {empty.path + " version"}, "a spawn given");
    const PW::ContentRead beside = content.Read({empty, kit});
    Same(Problems(beside), {kit.path + " pools[0].entries[0].rounds", empty.path + " version"}, "a spawn given beside a table that is wrong");
    Same(beside.checked, {kit.path, empty.path}, "both were checked");

    // Its own mistake is said beside the table's, and only its own point waits for it.
    content.folder.Write("spawns/leaver.json", R"({"version": 3, "id": "leaver", "character": "ghost", "loot": {"table": "gun_kit", "to": "ground", "seconds": 5}})");
    Same(Problems(content.Read({scene, kit})), {kit.path + " pools[0].entries[0].rounds", "spawns/leaver.json character", std::string(kScene) + " 601 size"}, "its own mistake beside the table's");
    // A table that is nobody's, with none that did not read.
    content.folder.Write("spawns/leaver.json", leaves("no_such"));
    const PW::ContentRead own = content.Read({scene});
    Same(Problems(own), {"spawns/leaver.json loot.table", std::string(kScene) + " 601 size"}, "a table nobody has");
    Same(Unread(own), {std::string(kScene) + " 701 < spawns/leaver.json"}, "its point waits, the other's does not");

    // The list of spawns itself: any monster's name may be on it, and only the points wait.
    const PW::ContentRead spawns = content.Read({scene, {"spawns/spawns.json", "{"}});
    Same(Problems(spawns), {"spawns/spawns.json ", std::string(kScene) + " 601 size"}, "the list of spawns");
    Same(Unread(spawns), {std::string(kScene) + " 701 < spawns/spawns.json", std::string(kScene) + " 702 < spawns/spawns.json"}, "what the list keeps waiting");
}

TEST_CASE("world: check: a monster's spawn that is wrong says in words what to change, at its field; one that is new is read") {
    const Checked content;
    const auto kind = [](const std::string& more) {
        return CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1}, "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000, "color": [1, 1, 1]}]},
            "remains_seconds": 1)" + more + "}";
    };
    const std::string hits = HitboxHead() + R"("shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]}]})";
    // One that stands and has no slots, and one that walks, hits nobody and has a slot fewer than gun_kit gives.
    content.folder.Kind("post", kind(""), hits);
    content.folder.Kind("walker", kind(R"(, "movement": {"mode": "walk", "movement_speed": 2, "step_height": 0.5, "turn_degrees_per_second": 240}, "corpse_slots": 1,
        "corpse_name": {"line": "character.walker.corpse_name", "text": "walker"})"), hits);
    content.folder.Characters({"player", "post", "walker"});
    const auto brain = [](const std::string& id, const std::string& action, const std::string& more = "") {
        return R"({"version": 5, "id": ")" + id + R"(", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8}]}, "hearing": 0, "states": [{"name": "only", "do": )" + action + more + "}]}";
    };
    content.folder.Write("brains/goes.json", brain("goes", R"({"action": "go", "to": "home"})"));
    content.folder.Write("brains/bites.json", brain("bites", R"({"action": "attack", "attack": "bite"})"));
    content.folder.Write("brains/sulks.json", brain("sulks", R"({"action": "stand"})", R"(, "mood": "gloomy")"));
    content.folder.Write("brains/brains.json", R"({"version": 1, "brains": ["goes.json", "bites.json", "sulks.json"]})");
    content.folder.Write("spawns/old.json", R"({"version": 3, "id": "old", "character": "post"})");
    content.folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["old.json"]})");

    // Not on the disk yet, neither its file nor its name on the list.
    const PW::ReplacedFile list{"spawns/spawns.json", R"({"version": 1, "spawns": ["old.json", "new.json"]})"};
    const auto monster = [](const std::uint32_t id, const std::string& spawn) {
        return ObjectOf(id, "monsters", R"({"at": [1, 0, 1], "yaw": 0, "spawn": ")" + spawn + "\"}");
    };
    const PW::ReplacedFile scene{kScene, SceneOf(monster(701, "old") + ", " + monster(702, "new"))};
    const auto fresh = [&](const std::string& character, const std::string& more, const std::string& id = "new") {
        return PW::ReplacedFile{"spawns/new.json", R"({"version": 3, "id": ")" + id + R"(", "character": ")" + character + "\"" + more + "}"};
    };
    const PW::ReplacedFile good = fresh("walker", R"(, "brain": "goes", "loot": {"table": "gun_kit", "to": "ground", "seconds": 5})");
    const PW::ContentRead right = content.Read({scene, list, good});
    Same(Problems(right), {}, "a new spawn");
    Same(right.checked, {list.path, good.path, kScene}, "a new spawn, its list and what names it");
    REQUIRE((right.content.has_value() && right.content->monsterSpawns.size() == 2U && right.content->monsterSpawns[1].loot.has_value()));
    CHECK_MESSAGE((right.content->monsterSpawns[1].id == "new" && right.content->monsterSpawns[1].loot->to == PW::LootPlace::Ground &&
                   right.content->monsterSpawns[1].loot->seconds == 5.0), "[pvp-check-data] a new spawn is what its file says");
    Same(content.Read({good}).unlisted, {good.path}, "one that its list does not name");

    // member: where; words: something of what is said to who makes it; others: the problems besides.
    const auto says = [&](const PW::ReplacedFile& file, const std::string& member, const std::string& words, const Paths& others = {}) {
        CAPTURE(file.text);
        const PW::ContentRead read = content.Read({scene, list, file});
        Paths expected{file.path + " " + member};
        expected.insert(expected.end(), others.begin(), others.end());
        Same(Problems(read), expected, "one that is wrong");
        REQUIRE((!read.problems.empty() && read.problems[0].what.message.has_value()));
        CHECK_MESSAGE(read.problems[0].what.message->ja.find(words) != std::string::npos, "[pvp-check-data] " << read.problems[0].what.message->ja);
        // The point of the one that reads was read. The other's waits, but for one that has another's id: that nobody is "new" is known.
        Same(Unread(read), others.empty() ? Paths{std::string(kScene) + " 702 < " + file.path} : Paths{}, "what waits for it");
    };
    says(fresh("player", ""), "character", "プレイヤー");
    says(fresh("post", R"(, "brain": "goes")"), "brain", "動けない");
    says(fresh("walker", R"(, "brain": "bites")"), "brain", "「bite」");
    says(fresh("walker", R"(, "brain": "sulks")"), "brain", "「gloomy」");
    says(fresh("post", R"(, "loot": {"table": "gun_kit"})"), "loot", "足もとの地面");
    says(fresh("walker", R"(, "loot": {"table": "gun_kit"})"), "loot.table", "2個出ることがありますが、死体の枠は1個");
    says(fresh("walker", "", "old"), "id", "同じID", {std::string(kScene) + " 702 spawn"});

    // One that is brought out again and again, and what it leaves stays: said of the point, which alone knows.
    const PW::ReplacedFile stays = fresh("walker", R"(, "loot": {"table": "gun_kit", "to": "ground"})");
    const PW::ReplacedFile again{kScene, SceneOf(ObjectOf(702, "monsters", R"({"at": [1, 0, 1], "yaw": 0, "spawn": "new", "respawn": {"seconds": 5}})"))};
    const PW::ContentRead piles = content.Read({again, list, stays});
    Same(Problems(piles), {std::string(kScene) + " 702 respawn"}, "one that comes again and leaves what stays");
    REQUIRE((piles.problems.size() == 1U && piles.problems[0].what.message.has_value()));
    CHECK_MESSAGE(piles.problems[0].what.message->ja.find("消えるまでの時間") != std::string::npos, "[pvp-check-data] " << piles.problems[0].what.message->ja);

    // One with a model: the player's body, with what only another's file has.
    std::filesystem::copy(content.folder.root / "characters/player", content.folder.root / "characters/double", std::filesystem::copy_options::recursive);
    std::string twin = content.With("characters/player/character.json", R"("movement": {)", R"("movement": {"turn_degrees_per_second": 240, )").text;
    twin.insert(twin.find('{') + 1, R"("remains_seconds": 1, )");
    const std::string id = R"("id": "player")";
    twin.replace(twin.find(id), id.size(), R"("id": "double")");
    content.folder.Write("characters/double/character.json", twin);
    content.folder.Characters({"player", "post", "walker", "double"});
    says(fresh("double", ""), "character", "モデル");
}

TEST_CASE("world: check: a character not saved yet is read, and one that is wrong says in words what to change, at its field") {
    const Checked content;
    const std::string body = R"("body": {"height": 1.5, "radius": 0.4, "eye_height": 1.1})";
    const std::string stays = R"("remains_seconds": 1)";
    const auto parts = [](const std::string& more = "", const std::string& name = "body") {
        return R"("health": {"maximum_hp": 100, "parts": [{"name": ")" + name + R"(", "permille": 1000, "color": [1, 1, 1]})" + more + "]}";
    };
    const std::string hand = R"(, {"name": "hand", "permille": 1000, "color": [1, 1, 1]})";
    const std::string box = R"({"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]})";
    const auto hits = [](const std::string& shapes) { return HitboxHead() + R"("shapes": [)" + shapes + "]}"; };
    const auto its = [&](const std::string& id, const std::string& hitbox, const std::string& members) {
        return PW::ReplacedFile{"characters/" + id + "/character.json",
                                CharacterHead() + R"("id": ")" + id + R"(", "hitbox": ")" + hitbox + R"(", )" + members + "}"};
    };
    content.folder.Write("characters/one.json", hits(box));
    content.folder.Write("characters/two.json", hits(box + ", " + box));
    content.folder.Write("characters/ball.json", hits(R"({"part": "body", "kind": "sphere", "offset": [0, 0.75, 0], "radius": 0.4})"));
    content.folder.Write("characters/hand.json", hits(box + R"(, {"part": "hand", "kind": "box", "offset": [1, 0.75, 0], "half": [0.1, 0.1, 0.1]})"));
    content.folder.Characters({"player"});
    content.folder.Write("spawns/old.json", R"({"version": 3, "id": "old", "character": "guard"})");
    content.folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["old.json"]})");
    // Neither its file nor its name on the list is on the disk; a spawn there names it already.
    const PW::ReplacedFile list{"characters/characters.json",
                                R"({"version": 2, "player": "player", "characters": ["player/character.json", "guard/character.json"]})"};
    const PW::ReplacedFile good = its("guard", "one.json", body + ", " + parts() + ", " + stays);
    const PW::ContentRead right = content.Read({list, good});
    Same(Problems(right), {}, "a new character");
    Same(right.checked, {list.path, good.path}, "a new character and its list");
    REQUIRE((right.content.has_value() && right.content->characters.kinds.size() == 2U));
    CHECK_MESSAGE(right.content->characters.kinds[1].name == "guard", "[pvp-check-data] a new character is what its file says");
    const PW::ReplacedFile other = its("nobody", "one.json", body + ", " + parts() + ", " + stays);
    Same(content.Read({list, good, other}).unlisted, {other.path}, "one that its list does not name");
    const PW::ContentRead missing = content.Read({list});
    Same(Problems(missing), {list.path + " characters[1]"}, "one whose file is not there");

    // member: where; words: something of what is said to who makes it.
    const auto says = [&](const PW::ReplacedFile& file, const std::string& member, const std::string& words) {
        CAPTURE(file.text);
        const PW::ReplacedFile item = content.With("items/nail_ammo/item.json", "{", "{");
        const PW::ContentRead read = content.Read({list, file, item});
        Same(Problems(read), {file.path + " " + member}, "one that is wrong");
        Same(Unread(read), {item.path + " < " + file.path}, "what waits for it");
        REQUIRE((!read.problems.empty() && read.problems[0].what.message.has_value()));
        const object_fps_pvp::data::Words& said = *read.problems[0].what.message;
        CHECK_MESSAGE((said.ja.find(words) != std::string::npos && !said.en.empty()), "[pvp-check-data] " << member << ": " << said.ja);
    };
    const auto guard = [&](const std::string& members, const std::string& hitbox = "one.json") { return its("guard", hitbox, members); };
    const std::string whole = parts() + ", " + stays;
    const auto with = [&](const std::string& more, const std::string& hitbox = "one.json") { return guard(body + ", " + whole + ", " + more, hitbox); };

    says({good.path, CharacterHead() + R"("id": "player", "hitbox": "one.json", )" + body + ", " + whole + "}"}, "id", "同じID");
    says(guard(R"("body": {"height": 1.5, "radius": 0.4, "eye_height": 1.6}, )" + whole), "body.eye_height", "目が体より上");
    says(guard(R"("body": {"height": 1.5, "radius": 0.4, "eye_height": 1.1, "crouch_height": 1.5, "crouch_eye_height": 1}, )" + whole), "body.crouch_height", "身長より低く");
    says(guard(R"("body": {"height": 1.5, "radius": 0.4, "eye_height": 1.1, "crouch_height": 1.2, "crouch_eye_height": 1, "crouch_walk_eye_height": 1.2}, )" + whole), "body.crouch_walk_eye_height", "立っているときの目の高さまで");
    says(guard(R"("body": {"height": 1.5, "radius": 0.8, "eye_height": 1.1}, )" + whole), "body.radius", "2 倍");
    // What a monster needs, and what goes with something else of it.
    says(guard(body + ", " + parts()), "remains_seconds", "モンスターには必要");
    says(with(R"("movement": {"mode": "walk", "movement_speed": 2})"), "movement.turn_degrees_per_second", "動くモンスターには必要");
    says(with(R"("health_bar": "screen")"), "name", "画面の上に出す");
    says(with(R"("corpse_slots": 1)"), "corpse_name", "死体を調べられる");
    says(with(R"("corpse_slots": 1, "equipment_slots": [{"name": "bag", "kind": "pocket"}])"), "corpse_slots", "身につける枠");
    says(with(R"("model_asset_id": "m")"), "animation_profile_asset_id", "全部書くか");
    says(guard(body + R"(, "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}]}, )" + stays), "health.parts[0].color", "色が必要");
    says(with(R"("name": {"line": "item.nail_ammo.name", "text": "guard"}, "corpse_name": {"line": "item.nail_ammo.name", "text": "body"})"), "corpse_name.line", "別の文");
    says(with(R"("default_weapon": "none/weapon.json")"), "default_weapon", "武器の一覧");
    says(with(R"("default_weapon": "patchwood_ak/weapon.json")"), "default_weapon", "弾を込める");
    // Its parts and its hit shapes, which are not changed here yet.
    says(guard(body + ", " + parts("", "trunk") + ", " + stays), "health.parts[0].name", "当たり判定の変更も必要"); // another name
    says(guard(body + ", " + whole, "hand.json"), "health.parts", "当たり判定の変更も必要");                              // one taken out
    says(guard(body + ", " + parts(hand) + ", " + stays), "health.parts[1].name", "当たり判定の変更も必要");
    says(guard(body + ", " + whole, "ball.json"), "health.parts[0].name", "箱だけ");
    // One the editor copied from one with a model has its own file alone.
    std::string twin = content.With("characters/player/character.json", R"("movement": {)", R"("movement": {"turn_degrees_per_second": 240, )").text;
    twin.insert(twin.find('{') + 1, R"("remains_seconds": 1, )");
    const std::string id = R"("id": "player")";
    twin.replace(twin.find(id), id.size(), R"("id": "guard")");
    says({good.path, twin}, "model_asset_id", "一緒に使うファイル");
    // The model's files name its parts too: of a part with another name it is the part that is told.
    const std::string head = R"("name": "head")";
    REQUIRE(twin.find(head) != std::string::npos);
    twin.replace(twin.find(head), head.size(), R"("name": "skull")");
    const PW::ContentRead renamedPart = content.Read({list, {good.path, twin}});
    REQUIRE(renamedPart.problems.size() == 1U);
    const auto& played = ShippedContent()->characters.Player().parts.list;
    const auto renamedAt = std::ranges::find(played, "head", &object_fps_pvp::sim::BodyPart::name) - played.begin();
    CHECK_MESSAGE(renamedPart.problems[0].what.member == "health.parts[" + std::to_string(renamedAt) + "].name",
                  "[pvp-check-data] " << renamedPart.problems[0].what.member);
    CHECK(renamedPart.problems[0].path == good.path);
    // The part that stands in the way.
    says(with(R"("solid_part": "body", "movement": {"mode": "walk", "movement_speed": 2, "turn_degrees_per_second": 240})"), "solid_part", "移動する");
    says(with(R"("solid_part": "head")"), "solid_part", "この名前の部位");
    says(with(R"("solid_part": "body")", "two.json"), "solid_part", "一つだけ");
    // Its attacks.
    const auto attack = [&](const std::string& more, const std::string& also = "") {
        return guard(body + ", " + parts(hand) + ", " + stays + also + R"(, "attacks": [{"name": "slam", "damage": 10, "reach_metres": 3, "windup_seconds": 1, "recovery_seconds": 1, "cooldown_seconds": 3, )" +
                         more + "}]", "hand.json");
    };
    const auto move = [](const std::string& part, const std::string& drop, const std::string& back) {
        return R"("radius_metres": 1, "height_metres": 2, "moves": [{"part": ")" + part + R"(", "landing": 1, "offset": [0, 0, 0], "above_metres": 1, "drop_seconds": )" + drop +
               R"(, "return_seconds": )" + back + "}]";
    };
    const std::string at = "attacks[0]";
    REQUIRE(Problems(content.Read({list, attack(move("hand", "0.2", "0.3"))})).empty());
    says(attack(move("foot", "0.2", "0.3")), at + ".moves[0].part", "この名前の部位");
    says(attack(move("hand", "1.5", "0.3")), at + ".moves[0].drop_seconds", "予備動作より長く");
    says(attack(move("hand", "0.2", "1.5")), at + ".moves[0].return_seconds", "硬直より長く");
    says(attack(move("body", "0.2", "0.3"), R"(, "solid_part": "body")"), "solid_part", "「slam」で動く");
    says(attack(R"("radius_metres": 1, "height_metres": 2, "landings": 2)"), at + ".landings", "見える相手を順番に");
    says(attack(R"("arc_degrees": 90, "exposes": {"part": "foot", "seconds": 0.5})"), at + ".exposes.part", "この名前の部位");
    says(attack(R"("arc_degrees": 90, "exposes": {"part": "hand", "seconds": 1.5})"), at + ".exposes", "硬直より長く");
    says(attack(R"("arc_degrees": 90, "gives": [{"effect": "none"}])"), at + ".gives[0].effect", "効果の一覧");

    // The players' own.
    std::filesystem::create_directories(content.folder.root / "characters/guard");
    content.folder.Write(good.path, good.text);
    const std::string player = "characters/player/character.json";
    says(content.With(player, R"("movement": {)", R"("movement": {"turn_degrees_per_second": 240, )"), "movement.turn_degrees_per_second", "プレイヤー");
    says(content.With(player, R"("id": "player")", R"("id": "player", "remains_seconds": 1)"), "remains_seconds", "プレイヤー");
    says(content.With(player, R"("permille")", R"("color": [1, 1, 1], "permille")"), "health.parts[0].color", "モデルのある");
    const PW::ReplacedFile renamed{list.path, R"({"version": 2, "player": "hero", "characters": ["player/character.json", "guard/character.json"]})"};
    const PW::ContentRead nobody = content.Read({renamed, good});
    Same(Problems(nobody), {list.path + " player"}, "no character of the id the players play");
    CHECK_MESSAGE(nobody.problems.at(0).what.message.has_value(), "[pvp-check-data] words for the players' character");
}

TEST_CASE("world: check: a weapon or an item that is wrong stops the reading: one problem, and every other file given waits for it") {
    const Checked content;
    const PW::ReplacedFile weapon = content.With("weapons/patchwood_ak/weapon.json", "\"version\": 3", "\"version\": 1");
    const PW::ReplacedFile fists{"weapons/fists/weapon.json", "{"};
    const PW::ReplacedFile item = content.With("items/nail_ammo/item.json", "\"stack\": 60", "\"stack\": 0");
    const PW::ReplacedFile scene{kScene, SceneOf(Extract(601, "0"))};
    const PW::ReplacedFile fresh{"weapons/inn/weapon.json", "{"};
    const PW::ContentRead stopped = content.Read({scene, {kLootIndex, "{}"}, item, fists, fresh, weapon});
    Same(Problems(stopped), {"weapons/patchwood_ak/weapon.json version"}, "the first weapon");
    Same(stopped.checked, {weapon.path}, "only the weapon that is wrong was checked");
    Same(Unread(stopped), {std::string(kScene) + " < " + weapon.path, "loot/loot.json < " + weapon.path, item.path + " < " + weapon.path, fists.path + " < " + weapon.path},
         "in the order they are given");
    // The weapons' list read: what is not on it is known.
    Same(stopped.unlisted, {fresh.path}, "a weapon on no list");

    const auto wrong = [&](const PW::ReplacedFile& file, const std::string& member, const bool words = true) {
        const PW::ContentRead read = content.Read({scene, file, content.With("weapons/fists/weapon.json", "{", "{")});
        Same(Problems(read), {file.path + " " + member}, "an item");
        CHECK_MESSAGE(read.problems.at(0).what.message.has_value() == words, "[pvp-check-data] words for " << member);
        Same(read.checked, {"weapons/fists/weapon.json", file.path}, "the weapons were checked, and the item that is wrong");
        Same(Unread(read), {std::string(kScene) + " < " + file.path}, "the scene waits for the item");
    };
    wrong(item, "stack", false);
    wrong(content.With(item.path, "\"nail_ammo\"", "\"nailer_v2\""), "id");
    wrong(content.With("items/nailer_v2/item.json", "nailer_v2/weapon.json", "none/weapon.json"), "weapon");
    // The shipped list of effects is empty: any it names is not there.
    const auto used = [&](const std::string& what) {
        return content.With(item.path, R"("ammo": { "caliber": "nail" })", R"("use": {"take": {"seconds": 1, "walk": 1000, )" + what + "}}");
    };
    wrong(used(R"("gives": [{"effect": "slow"}])"), "use.take.gives[0].effect");
    wrong(used(R"("hp": 1, "cures": ["slow"])"), "use.take.cures[0]");
    wrong(content.With(item.path, "\"pack\"", "\"hat\""), "slots[1]");
    wrong(content.With(item.path, "item.nail_ammo.name", "item.nailer_v2.name"), "name.line");

    // A weapon that does not go with the players' character is what is wrong, though the character's files say so.
    for (const auto& [third, member] : {std::pair{R"("hold": "no_such")", "third_person.hold"}, std::pair{R"("hold": "rifle", "rules": "no.such")", "third_person.rules"}}) {
        const PW::ReplacedFile held = content.With("weapons/patchwood_ak/weapon.json", "\"hold\": \"rifle\"", third);
        const PW::ContentRead read = content.Read({scene, held, item});
        Same(Problems(read), {held.path + " " + member}, member);
        Same(read.checked, {held.path}, member);
        Same(Unread(read), {std::string(kScene) + " < " + held.path, item.path + " < " + held.path}, member);
        CHECK_MESSAGE(read.problems.at(0).error.find("/" + held.path + ": third_person ") != std::string::npos, "[pvp-check-data] " << read.problems.at(0).error);
    }

    // What stops the reading and is no kind given says its place too.
    const auto place = [&](const std::string& path, const std::string& because) {
        const std::string before = ContentFolder::ReadText(content.folder.root / path);
        content.folder.Write(path, "{");
        Same(Unread(content.Read({scene})), {std::string(kScene) + " < " + because}, path);
        content.folder.Write(path, before);
    };
    place("characters/characters.json", "characters/characters.json");
    place("characters/player/character.json", "characters/player/character.json");
    place("maps/arenas.json", "maps/arenas.json");

    // The maps say which scenes there are, and a map does not read.
    content.folder.Write("maps/pvp_arena.json", "{");
    const PW::ContentRead maps = content.Read({scene, item, {"rules/base.txt", ""}});
    Same(Unread(maps), {std::string(kScene) + " < maps/pvp_arena.json", item.path + " < maps/pvp_arena.json"}, "a map");
    Same(maps.unknown, {"rules/base.txt"}, "a file of no kind, though the maps do not read");
}

TEST_CASE("world: check: of the raw material, and what a weapon's clips sound by, nothing is said, also behind a weapon that is wrong") {
    const Checked content;
    const Paths paths{"weapons/fists/viewmodel/fists_viewmodel.json", "weapons/fists/viewmodel/viewmodel.anim_events.json", "weapons/inn/viewmodel/viewmodel.event_sounds.json",
                      "weapons/patchwood_ak/world/textures/Sheet.png", "characters/player/models/Player_V20.fbx", "audio/new.wav"};
    std::vector<PW::ReplacedFile> given;
    for (const std::string& path : paths) given.push_back({path, "{"});
    for (const std::string stops : {"", "weapons/patchwood_ak/weapon.json", "weapons/weapons.json"}) { // the last is not read, so nothing says what it lists
        if (!stops.empty()) { given.resize(paths.size()); given.push_back(content.With(stops, "\"version\": ", "\"version\": 9")); }
        const PW::ContentRead read = content.Read(given);
        CHECK(read.problems.size() == (stops.empty() ? 0 : 1));
        Same(read.unlisted, paths, "all of them");
        CHECK_MESSAGE((read.unknown.empty() && read.unread.empty()), "[pvp-check-assets] one is said to be read here, or to be of no kind");
    }
    for (const std::string path : {"audio/more/new.wav", "audio", "audio/new.json", "characters/player/models/", "weapons/fists/viewmodel/models.fbx"}) {
        CHECK_MESSAGE(content.Read({{path, "{"}}).unknown == Paths{path}, "[pvp-check-assets] " << path);
    }
}

TEST_CASE("world: check: an effect that is wrong stops the reading, by its member; its line is the content's, before the items' and the merchants'") {
    const Checked content;
    const PW::ReplacedFile index{"effects/effects.json", R"({"version": 1, "effects": ["slow.json", "quick.json"]})"};
    const auto effect = [](const std::string& id, const std::string& line, const std::string& change) {
        return PW::ReplacedFile{"effects/" + id + ".json", R"({"version": 1, "id": ")" + id + R"(", "name": {"line": ")" + line +
                                                               R"(", "text": "other"}, "good": false, "changes": {"movement_speed": )" + change + "}}"};
    };
    const PW::ReplacedFile slow = effect("slow", "effect.slow.name", "-200");
    const PW::ReplacedFile quick = effect("quick", "effect.quick.name", "200");
    const PW::ReplacedFile item = content.With("items/nail_ammo/item.json", "{", "{");
    const PW::ContentRead right = content.Read({index, slow, quick});
    Same(Problems(right), {}, "two effects");
    Same(right.checked, {index.path, slow.path, quick.path}, "the effects and their list are checked");
    REQUIRE(right.content.has_value());
    CHECK_MESSAGE(right.content->effects.size() == 2U, "[pvp-effect-check] the effects given are the content's");

    const auto stops = [&](PW::ReplacedFile wrong, const std::string& member) {
        wrong.path = quick.path;
        const PW::ContentRead read = content.Read({index, slow, wrong, item});
        Same(Problems(read), {quick.path + " " + member}, "an effect");
        Same(Unread(read), {slow.path + " < " + quick.path, item.path + " < " + quick.path}, "what waits for it");
    };
    stops(effect("quick", "effect.quick.name", "10001"), "changes.movement_speed");
    stops(effect("slow", "effect.quick.name", "200"), "id");
    PW::ReplacedFile twice = effect("quick", "effect.slow.name", "200");
    twice.text.replace(twice.text.find("other"), 5, "another");
    stops(twice, "name.line");

    // The list itself.
    const PW::ContentRead broken = content.Read({{index.path, "{}"}, slow, item});
    Same(Problems(broken), {index.path + " "}, "a list that does not read");
    Same(Unread(broken), {slow.path + " < " + index.path, item.path + " < " + index.path}, "what waits for the list");
    Same(Problems(content.Read({index, slow})), {index.path + " effects[1]"}, "a list that names a file not there");

    const PW::ReplacedFile taken = effect("quick", "item.nail_ammo.name", "200");
    Same(Problems(content.Read({index, slow, taken})), {item.path + " name.line"}, "an effect's line in an item");
    Same(Problems(content.Read({index, slow, effect("quick", "outfitter.greeting", "200")})), {"merchants/outfitter/merchant.json greeting.line"},
         "an effect's line in a merchant");
    // The Client loads the merchants on its own, by the same rule.
    PW::GameContent game = *ShippedContent();
    std::string error;
    CHECK_MESSAGE(PW::LoadMerchants(PVP_CONTENT_ROOT, game, error).has_value(), "[pvp-effect-check] " << error);
    game.effects.push_back({.id = "quick", .name = {"outfitter.greeting", "other"}, .every = {}, .changes = object_fps_pvp::sim::EffectChanges{200}});
    CHECK_FALSE_MESSAGE(PW::LoadMerchants(PVP_CONTENT_ROOT, game, error).has_value(), "[pvp-effect-check] an effect's line, as a merchant is loaded alone");
}

TEST_CASE("world: check: a line id with another text is said of the later file: an item's before a merchant's, a merchant's in the list's order") {
    const Checked content;
    const std::string first = "merchants/outfitter/merchant.json";
    const std::string second = "merchants/smith/merchant.json";
    const PW::ReplacedFile index = content.With("merchants/merchants.json", "\"outfitter/merchant.json\"", "\"outfitter/merchant.json\", \"smith/merchant.json\"");
    const auto smith = [](const std::string& id, const std::string& greeting, const std::string& noRoom) {
        return R"({"version": 1, "id": ")" + id + R"(", "name": "Smith", "greeting": )" + greeting + R"(, "no_room": )" + noRoom +
               R"(, "offers": [{"id": "pack", "name": "Pack", "items": [{"item": "pack_basic"}]}]})";
    };
    const std::string own = R"({"line": "smith.own", "text": "own"})";
    const auto said = [&](const std::string& text) { return Problems(content.Read({index, {second, text}})); };
    Same(said(smith("smith", own, R"({"line": "outfitter.greeting", "text": "other"})")), {second + " no_room.line"}, "two merchants");
    Same(said(smith("smith", R"({"line": "item.nail_ammo.name", "text": "other"})", own)), {second + " greeting.line"}, "an item and a merchant");
    Same(said(smith("smith", R"({"line": "item.nail_ammo.name", "text": "釘"})", own)), {}, "one text in two places");
    Same(said(smith("outfitter", own, own)), {second + " no_room"}, "one line id in one merchant");
    Same(said(smith("outfitter", own, R"({"line": "smith.b", "text": "b"})")), {second + " id"}, "two merchants of one id");
    Same(Problems(content.Read({content.With(first, "outfitter.greeting", "item.nail_ammo.name")})), {first + " greeting.line"}, "the shipped merchant");
    // A World needs no merchant: it loads, whatever the merchants are.
    content.folder.Write(first, "{");
    std::string error;
    CHECK_MESSAGE(PW::LoadGameContent(content.folder.root.string(), error).has_value(), "[pvp-check-data] a World without merchants: " << error);
}

namespace {

constexpr const char* kQuestIndex = "quests/quests.json";

std::string QuestPath(const std::string& id) { return "quests/" + id + "/quest.json"; }

// The shipped content with these quests in place of its own.
struct CheckedQuests final {
    Checked content;
    // after: as the file writes it. name: its line's id (none: its own).
    struct Given final {
        std::string id;
        std::string after = "[]";
        std::string name{};
        std::string objectives = R"([{"id": "nails", "deliver": {"item": "nail_ammo", "count": 5}}])";
    };
    static PW::ReplacedFile File(const Given& quest) {
        const std::string line = quest.name.empty() ? "quest." + quest.id + ".name" : quest.name;
        return {.path = QuestPath(quest.id), .text = R"({"version": 1, "id": ")" + quest.id + R"(", "name": {"line": ")" + line +
                                                     R"(", "text": "Name"}, "text": {"line": "quest.)" + quest.id + R"(.text", "text": "Text"}, "after": )" +
                                                     quest.after + R"(, "objectives": )" + quest.objectives + R"(, "reward": {"items": [{"item": "pack_basic"}]}})"};
    }
    // broken: the files that are no JSON, and stay on the list.
    [[nodiscard]] PW::ContentRead Read(const std::vector<Given>& quests, const Paths& broken = {}) const {
        std::vector<PW::ReplacedFile> files{{kQuestIndex, {}}};
        std::string list;
        for (const Given& quest : quests) {
            files.push_back(File(quest));
            if (std::ranges::find(broken, quest.id) != broken.end()) files.back().text = R"({"version": 1, "id": ")" + quest.id + "\"}";
            list += (list.empty() ? "\"" : ", \"") + quest.id + "/quest.json\"";
        }
        files.front().text = R"({"version": 1, "quests": [)" + list + "]}";
        return content.Read(files);
    }
};

} // namespace

TEST_CASE("world: check: a new quest is read when the list names it; what is wrong between its fields is said of the one to change") {
    const CheckedQuests quests;
    const PW::ContentRead right = quests.Read({{"first", R"(["second"])"}, {"second"}, {"third", R"(["first", "second"])"}});
    Same(Problems(right), {}, "three quests, one after a later one");
    Same(right.checked, {kQuestIndex, QuestPath("first"), QuestPath("second"), QuestPath("third")}, "they are checked");

    const PW::ContentRead twice = quests.Read({{"first", "[]", {}, R"([{"id": "a", "deliver": {"item": "nail_ammo", "count": 5}},
        {"id": "b", "deliver": {"item": "case_file", "count": 1}}, {"id": "c", "deliver": {"item": "nail_ammo", "count": 60}}])"}, {"second"}});
    Same(Problems(twice), {QuestPath("first") + " objectives[2].deliver.item"}, "one item asked for twice: the later one");
    REQUIRE((twice.problems.size() == 1U && twice.problems[0].what.message));
    CHECK_MESSAGE(twice.problems[0].what.message->ja == "「釘」はもう入っています。個数をまとめてください", "[pvp-quest-check] " << twice.problems[0].what.message->ja);
    Same(twice.checked, {kQuestIndex, QuestPath("first"), QuestPath("second")}, "the other quest is read");

    Same(Problems(quests.Read({{"first", "[]", {}, R"([{"id": "a", "deliver": {"item": "nail_ammo", "count": 0}}])"}})),
         {QuestPath("first") + " objectives[0].deliver.count"}, "a count");
    PW::ReplacedFile again = CheckedQuests::File({"first"});
    again.path = QuestPath("again");
    const std::string both = R"({"version": 1, "quests": ["first/quest.json", "again/quest.json"]})";
    Same(Problems(quests.content.Read({{kQuestIndex, both}, CheckedQuests::File({"first"}), again})), {QuestPath("again") + " id"}, "two quests of one id");
}

TEST_CASE("world: check: a quest after none, or after itself round a ring, is said at the one that leads there; one after a file that is wrong waits") {
    const CheckedQuests quests;
    Same(Problems(quests.Read({{"first"}, {"second", R"(["first", "gone"])"}})), {QuestPath("second") + " after[1]"}, "after no quest");

    // Each quest of the ring, by its own way in; one that only comes after the ring has nothing to change.
    const PW::ContentRead ring =
        quests.Read({{"outside", R"(["a"])"}, {"alone"}, {"a", R"(["alone", "c"])"}, {"b", R"(["a"])"}, {"c", R"(["b", "alone"])"}});
    Same(Problems(ring), {QuestPath("a") + " after[1]", QuestPath("b") + " after[0]", QuestPath("c") + " after[0]"}, "a ring");
    REQUIRE((ring.problems.size() == 3U && ring.problems[0].what.message));
    CHECK_MESSAGE(ring.problems[0].what.message->ja == "この依頼に戻ってきます。これでは受けられません", "[pvp-quest-check] the ring's words");
    Same(Problems(quests.Read({{"first", R"(["first"])"}})), {QuestPath("first") + " after[0]"}, "after itself");

    const PW::ContentRead waits = quests.Read({{"first"}, {"second", R"(["first"])"}, {"third", R"(["second"])"}}, {"first"});
    Same(Problems(waits), {QuestPath("first") + " name"}, "the one that is wrong");
    Same(Unread(waits), {QuestPath("second") + " < " + QuestPath("first")}, "the one after it waits, and the next has all it names");
    Same(waits.checked, {kQuestIndex, QuestPath("first"), QuestPath("third")}, "the rest is read");
    // What can be changed here is said, though another of its quests waits.
    const PW::ContentRead both = quests.Read({{"first"}, {"second", R"(["first", "gone", "second"])"}, {"third", R"(["first", "third"])"}}, {"first"});
    Same(Problems(both), {QuestPath("first") + " name", QuestPath("second") + " after[1]", QuestPath("third") + " after[1]"}, "one that waits and is wrong");
    REQUIRE((both.problems.size() == 3U && both.problems[1].what.message));
    CHECK_MESSAGE(both.problems[1].what.message->ja == "その依頼はありません", "[pvp-quest-check] the words of no quest");
    Same(Unread(both), {}, "one that is wrong does not wait too");
    // A file whose id is not known may be any quest that is not found.
    std::vector<PW::ReplacedFile> unknown{{kQuestIndex, R"({"version": 1, "quests": ["first/quest.json", "second/quest.json"]})"},
                                          {QuestPath("first"), "{"}, CheckedQuests::File({"second", R"(["gone"])"})};
    Same(Unread(quests.content.Read(unknown)), {QuestPath("second") + " < " + QuestPath("first")}, "a file that is no JSON");
    unknown.erase(unknown.begin() + 1);
    const PW::ContentRead absent = quests.content.Read(unknown);
    Same(Problems(absent), {std::string(kQuestIndex) + " quests[0]"}, "a file that is not there");
    Same(Unread(absent), {QuestPath("second") + " < " + kQuestIndex}, "a file that is not there");
}

TEST_CASE("world: check: a quest's line id with another text is said of the quest: the items and the merchants are read before") {
    const CheckedQuests quests;
    for (const std::string taken : {"item.nail_ammo.name", "outfitter.greeting", "character.player.corpse_name"}) {
        Same(Problems(quests.Read({{"first", "[]", taken}})), {QuestPath("first") + " name.line"}, taken);
    }
    Same(Problems(quests.Read({{"first"}, {"second", "[]", "quest.first.text"}})), {QuestPath("second") + " name.line"}, "two quests");
    // It is a quest all the same: one after it is right. And it has one problem, whatever it comes after.
    const PW::ContentRead one = quests.Read({{"first", "[]", "outfitter.greeting"}, {"second", R"(["first"])"}});
    Same(Problems(one), {QuestPath("first") + " name.line"}, "one after it");
    const PW::ContentRead both = quests.Read({{"first"}, {"second", R"(["first"])", "outfitter.greeting"}}, {"first"});
    Same(Unread(both), {}, "one that is wrong itself does not wait");

    // A World needs no quest: it loads, whatever the quests are.
    quests.content.folder.Write(QuestPath("lost_papers"), "{");
    std::string error;
    CHECK_MESSAGE(PW::LoadGameContent(quests.content.folder.root.string(), error).has_value(), "[pvp-check-data] a World without quests: " << error);
}

TEST_CASE("world: check: what a monster has not, a longest rest under the shortest and a route out of its area are said at their members") {
    const Checked content;
    Minded(content.folder);
    const auto said = [&](const std::string& objects) { return Joined(Problems(content.Read({{kScene, SceneOf(objects)}}))); };
    const std::string scene(kScene);
    // The boss, in the area its bar asks for; what is off it need not have.
    const std::string area = ObjectOf(1101, "areas", R"({"at": [5, 0, 4], "yaw": 0, "size": [8, 4, 8]})");
    const auto boss = [&](const std::string& more) { return said(Spirit(701, more, "inn_keeper") + ", " + area); };
    CHECK_MESSAGE(boss(R"(, "patrol": false, "investigate": false, "search": false)").empty(), "[mp2-has-not] off");
    for (const std::string name : {"patrol", "investigate", "search"}) {
        CHECK_MESSAGE(boss(", \"" + name + "\": true") == scene + " 701 " + name + "; ", "[mp2-has-not] " << name);
    }
    CHECK_MESSAGE(boss(Route({"[5, 0, 5]"}, "back")) == scene + " 701 route; ", "[mp2-has-not] a route");
    const auto words = content.Read({{kScene, SceneOf(Spirit(701, R"(, "patrol": true)", "inn_keeper"))}});
    REQUIRE((!words.problems.empty() && words.problems[0].what.message));
    CHECK_MESSAGE(words.problems[0].what.message->ja == "この行動には「見回る」がありません", "[mp2-has-not] " << words.problems[0].what.message->ja);

    const std::string rests = R"(, "route": {"points": [{"at": [5, 0, 5]}], "at_end": "back", "rest_seconds": 3, "rest_to_seconds": 2})";
    CHECK_MESSAGE(said(Spirit(701, rests)) == scene + " 701 route.rest_to_seconds; ", "[mp2-route] " << said(Spirit(701, rests)));

    // On or off, the third point is out of the area (z to 8); without the area there is nothing to be out of.
    for (const std::string off : {"", R"(, "patrol": false)"}) {
        const std::string out = Spirit(701, off + Route({"[5, 0, 5]", "[5, 0, 8]", "[5, 0, 9]"}, "back"));
        CHECK_MESSAGE(said(out + ", " + area) == scene + " 701 route.points[2].at; ", "[mp2-area] " << said(out + ", " + area));
        CHECK_MESSAGE(said(out).empty(), "[mp2-area] " << said(out));
    }
}

TEST_CASE("world: check: a stretch of a route that cannot be walked is a warning at the point it goes to, and the content is read all the same") {
    const Checked content;
    Minded(content.folder);
    TwoRooms(content.folder);
    const std::string here = "[5, 0, 8]", there = "[12, 0, 8]", beside = "[12, 0, 12]";
    const auto warned = [&](const std::string& objects) {
        PW::ContentRead read = content.Read({{kScene, SceneOf(objects)}});
        CHECK_MESSAGE((read.content.has_value() && read.problems.empty()), "[mp2-warning] it is read: " << Joined(Problems(read)));
        read.problems = std::move(read.warnings);
        return read.problems;
    };
    const auto at = [&](const std::string& more) {
        std::string members;
        for (const PW::ContentProblem& one : warned(Spirit(701, more))) {
            CHECK_MESSAGE((one.path == kScene && one.what.object == 701 && one.what.message), "[mp2-warning] of the point");
            members += one.what.member + "; ";
        }
        return members;
    };
    CHECK_MESSAGE(at("").empty(), "[mp2-warning] no route");
    CHECK_MESSAGE(at(Route({here}, "loop")).empty(), "[mp2-warning] one it can walk");
    CHECK_MESSAGE(at(Route({here, there, beside}, "back")) == "route.points[1].at; ", "[mp2-warning] into the next room");
    CHECK_MESSAGE(at(Route({there, here}, "back")) == "route.points[0].at; route.points[1].at; ", "[mp2-warning] there and back: two");
    CHECK_MESSAGE(at(Route({there, beside}, "loop")) == "route.points[0].at; route.at_end; ", "[mp2-warning] and home from there");
    CHECK_MESSAGE(at(Route({"[5, 5, 8]", here}, "back")) == "route.points[0].at; route.points[1].at; ", "[mp2-warning] to and from where nobody can stand");
    CHECK_MESSAGE(at(R"(, "patrol": false)" + Route({there}, "back")) == "route.points[0].at; ", "[mp2-warning] off");
    const auto words = warned(Spirit(701, Route({here, there}, "back")));
    REQUIRE(words.size() == 1U);
    CHECK_MESSAGE(words[0].what.message->ja == "地点 1 から 2 へは歩いて行けません", "[mp2-warning] " << words[0].what.message->ja);
    CHECK_MESSAGE(warned(Spirit(701, Route({there}, "back")) + ", " + Spirit(702, Route({there}, "back"))).size() == 2U, "[mp2-warning] each point's");

    // Two maps of the scene: once. The second's own scene is looked at too.
    const std::string map = "maps/pvp_arena.json", arena = ContentFolder::ReadText(content.folder.root / map);
    std::string other = content.With(map, "\"pvp_training_v1\"", "\"other_arena\"").text;
    content.folder.Arenas({{"pvp_arena.json", arena}, {"other.json", other}});
    CHECK_MESSAGE(at(Route({there}, "back")) == "route.points[0].at; ", "[mp2-warning] for two maps once");
    other.replace(other.find(kScene), std::string(kScene).size(), "scenes/other.json");
    content.folder.Arenas({{"pvp_arena.json", arena}, {"other.json", other}});
    const auto second = content.Read({{kScene, SceneOf("")}, {"scenes/other.json", SceneOf(Spirit(701, Route({there}, "back")))}}).warnings;
    CHECK_MESSAGE((second.size() == 1U && second[0].path == "scenes/other.json"), "[mp2-warning] the second map's: " << second.size());
}

TEST_CASE("world: check: a map without a surface is said once, of no object, when a monster that walks comes out on it") {
    const Checked content;
    Minded(content.folder);
    PropModel(content.folder);
    Bodies(content.folder);
    WithoutSurface(content.folder);
    const auto warnings = [&](const std::string& objects) { return Warned(content.Read({{kScene, SceneOf(objects)}})); };
    CHECK_MESSAGE(warnings(Spirit(701, "") + ", " + Spirit(702, Route({"[5, 0, 8]"}, "back"))) == kNever, "[mp2-no-surface] once");
    CHECK_MESSAGE(warnings(Spirit(701, "") + ", " + kProp) == kNever, "[mp2-no-surface] beside a prop");
    // Whatever it does of its own, it walks to whom it hunts.
    CHECK_MESSAGE(warnings(Spirit(701, R"(, "patrol": false)")) == kNever, "[mp2-no-surface] none patrols");
    // The boss never walks; nor does one without a brain, whatever its legs can do.
    CHECK_MESSAGE(warnings(Spirit(701, "", "inn_keeper") + ", " + kBossArea).empty(), "[mp2-no-surface] none walks");
    CHECK_MESSAGE(warnings(ObjectOf(801, "chests", R"({"at": [1, 0, 1], "yaw": 0, "color": [1, 1, 1], "size": [1, 1, 1], "table": "gun_kit", "slots": 12})")).empty(),
                  "[mp2-no-surface] no monster");
    content.folder.Write("brains/stalker.json", R"({"version": 5, "id": "stalker", "think_seconds": 0.1, "hearing": 0,
        "sight": {"zones": [{"degrees": 1, "from_metres": 0, "to_metres": 0.1}]}, "states": [{"name": "calm", "do": {"action": "stand"}}]})");
    CHECK_MESSAGE(warnings(Spirit(701, "")) == kNever, "[mp2-no-surface] its brain has no patrol");
    content.folder.Write("spawns/hooded_spirit.json", R"({"version": 3, "id": "hooded_spirit", "character": "hooded_spirit"})");
    CHECK_MESSAGE(warnings(Spirit(701, "")).empty(), "[mp2-no-surface] it has no brain");
}

TEST_CASE("world: check: a map whose things that stop a body are not those its surface was calculated with is said to have changed") {
    const Checked content;
    Minded(content.folder);
    PropModel(content.folder);
    const auto door = [](const std::string& hinge, const std::string& width, const std::string& more) {
        return ObjectOf(1, "doors", R"({"hinge": )" + hinge + R"(, "yaw": 0, "width": )" + width + R"(, "height": 2.1, "thickness": 0.1, "swing": 1.5, )" + more + "}");
    };
    const auto chest = [](const std::string& yaw, const std::string& more) {
        return ObjectOf(801, "chests", R"({"at": [8, 0, 8], "size": [1, 1, 1], "slots": 12, "yaw": )" + yaw + ", " + more + "}");
    };
    const std::string plain = R"("color": [0.5, 0.3, 0.2])", kit = R"("color": [0.2, 0.8, 0.9], "table": "gun_kit")";
    const std::string shut = door("[14, 0, 4]", "1", plain), box = chest("0", kit), boss = Spirit(702, "", "inn_keeper") + ", " + kBossArea;
    content.folder.Write(kScene, SceneOf(shut + ", " + box + ", " + Spirit(701, "")));
    TwoRooms(content.folder);
    const auto said = [&](const std::string& objects) { return Warned(content.Read({{kScene, SceneOf(objects)}})); };

    CHECK_MESSAGE(Warned(content.Read({})).empty(), "[nr-changed] as it was calculated");
    CHECK_MESSAGE(said(door("[14, 0, 4.5]", "1", plain) + ", " + box) == kChanged, "[nr-changed] moved");
    CHECK_MESSAGE(said(shut + ", " + chest("0.5", kit)) == kChanged, "[nr-changed] turned");
    CHECK_MESSAGE(said(door("[14, 0, 4]", "1.2", plain) + ", " + box) == kChanged, "[nr-changed] of another size");
    CHECK_MESSAGE(said(shut) == kChanged, "[nr-changed] removed");
    CHECK_MESSAGE(said(shut + ", " + box + ", " + boss) == kChanged, "[nr-changed] one that does not walk stands there");
    // What does not stand in the way, and the order in the file; without a monster that walks the surface stays as it is.
    CHECK_MESSAGE(said(chest("0", R"("color": [0, 0, 0], "table": "training_supply")") + ", " + door("[14, 0, 4]", "1", R"("open": true, "color": [1, 1, 1])") + ", " +
                       ObjectOf(701, "monsters", R"({"at": [9, 0, 4], "yaw": 1, "spawn": "hooded_spirit"})"))
                      .empty(),
                  "[nr-changed] colors, contents, a monster's place");
    CHECK_MESSAGE(said(shut + ", " + box).empty(), "[nr-changed] moved back");
    CHECK_MESSAGE(said(shut + ", " + box + ", " + kProp) == kChanged, "[nr-changed] a prop");
    content.folder.Write(kScene, SceneOf(shut + ", " + box + ", " + Spirit(701, "") + ", " + kProp));
    const auto withProp = PW::AskNavSettings(content.folder.root.string(), PW::SceneKinds(), kArena);
    CHECK_MESSAGE((withProp && withProp->settings.empty() && withProp->refused && withProp->refused->en.find("1201") != std::string::npos),
                  "[nr-props-refused] a prop is not left out without a word");

    // Only one that never walks: its map has a surface all the same.
    content.folder.Write(kScene, SceneOf(shut + ", " + boss));
    Calculated(content.folder);
    CHECK_MESSAGE(Warned(content.Read({})).empty(), "[nr-changed] calculated with the boss alone");
    CHECK_MESSAGE(said(shut + ", " + box + ", " + boss) == kChanged, "[nr-changed] a chest beside the boss");
}

TEST_CASE("world: check: a surface that was not calculated from the files there now is said to have changed") {
    const Checked content;
    Minded(content.folder);
    TwoRooms(content.folder);
    const ContentFolder& folder = content.folder;
    const auto with = [&](const std::string& path, const std::string& text) {
        const std::string before = ContentFolder::ReadText(folder.root / path);
        folder.Write(path, text);
        const std::string said = Warned(content.Read({}));
        folder.Write(path, before);
        CHECK_MESSAGE(Warned(content.Read({})).empty(), "[nr-stale] back as it was: " << path);
        return said;
    };
    CHECK_MESSAGE(with(kTerrain, "{ }") == kChanged, "[nr-stale] another terrain");
    CHECK_MESSAGE(with(kSettings, Settings(folder) + "\n") == kChanged, "[nr-stale] settings nothing was baked from");
    CHECK_MESSAGE(with(kSettings, "{") == kChanged, "[nr-stale] settings that do not read");
    CHECK_MESSAGE(with(kBodies, content.With(kBodies, "1.8", "1.7").text) == kChanged, "[nr-stale] another table of bodies");
    CHECK_MESSAGE(with(kBodies, "{") == kChanged, "[nr-stale] a table that does not read");
    CHECK_MESSAGE(with("asset_catalog.json", content.With("asset_catalog.json", "tiles/tile.json", "tiles/other.json").text) == kChanged, "[nr-stale] another tile is registered");

    // The cells are the author's: made again, they are those there were.
    folder.Write(kSettings, content.With(kSettings, "\"size\": 0.125", "\"size\": 0.25").text);
    CHECK_MESSAGE(Settings(folder).find("\"size\": 0.25") != std::string::npos, "[nr-voxel] " << Settings(folder));
    Calculated(folder);

    // Settings of a scene that is another now, with nothing baked from them.
    const std::string scene = ContentFolder::ReadText(folder.root / kScene), settings = ContentFolder::ReadText(folder.root / kSettings);
    folder.Write(kScene, SceneOf(Chest(801, "12")));
    CHECK_MESSAGE(Warned(content.Read({})) == kChanged, "[nr-stale] the scene changed");
    folder.Write(kSettings, Settings(folder));
    CHECK_MESSAGE(Warned(content.Read({})) == kChanged, "[nr-stale] only the settings are new");
    Calculated(folder);
    CHECK_MESSAGE(Warned(content.Read({})).empty(), "[nr-stale] calculated");
    folder.Write(kScene, scene);
    folder.Write(kSettings, settings);
    CHECK_MESSAGE(Warned(content.Read({})) == kChanged, "[nr-stale] only the settings are the old ones");
}

TEST_CASE("world: check: a kind of monster no size fits is said at the first of its points, and the rest is as without it") {
    const Checked content;
    Minded(content.folder);
    TwoRooms(content.folder);
    const std::string kind = "characters/hooded_spirit/character.json";
    std::string wide = ContentFolder::ReadText(content.folder.root / kind);
    const std::size_t radius = wide.find("\"radius\": ", wide.find("\"body\":"));
    REQUIRE(radius != std::string::npos);
    wide.replace(radius, wide.find_first_of(",}", radius) - radius, "\"radius\": 0.75");
    content.folder.Write(kind, wide);
    content.folder.Write(kScene, SceneOf(Spirit(701, "") + ", " + Spirit(702, "")));
    CHECK_MESSAGE(Warned(content.Read({})) == kFitsNone, "[nr-fits-none] its map has a surface");
    // One it fits, that the arena names no surface of.
    const std::string bodies = ContentFolder::ReadText(content.folder.root / kBodies);
    content.folder.Write(kBodies, content.With(kBodies, "\"bodies\": [", R"("bodies": [{"name": "large", "radius": 1, "height": 2.5, "max_step": 0.5}, )").text);
    Calculated(content.folder);
    CHECK_MESSAGE(Warned(content.Read({})) == kChanged, "[nr-bodies] calculated for another body than the arena's surface");
    CHECK_MESSAGE(Settings(content.folder).find("medium") == std::string::npos, "[nr-bodies] only what its monsters need: " << Settings(content.folder));
    content.folder.Write(kBodies, bodies);
    CHECK_MESSAGE(Warned(content.Read({})) == kChanged + kFitsNone, "[nr-fits-none] beside a map that changed");
    // Without one, there is nothing to calculate for it.
    WithoutSurface(content.folder);
    CHECK_MESSAGE(Warned(content.Read({})) == kFitsNone, "[nr-fits-none] its map has none");
    const auto answer = PW::AskNavSettings(content.folder.root.string(), PW::SceneKinds(), kArena);
    REQUIRE(answer.has_value());
    const std::string text = PW::NavAnswerText(*answer);
    CHECK_MESSAGE((answer->notNeeded && answer->leftOut.size() == 1U && text.find("\"left_out\"") != std::string::npos && text.find("701") != std::string::npos),
                  "[nr-fits-none] " << text);
}

TEST_CASE("world: check: of a scene on more than one terrain each is asked after, and the same is said once") {
    const Checked content;
    Minded(content.folder);
    content.folder.Write(kScene, SceneOf(Spirit(701, "")));
    TwoRooms(content.folder);
    const std::string arena = ContentFolder::ReadText(content.folder.root / kArena);
    WithoutSurface(content.folder);
    const auto on = [&](const std::string& id, const std::string& map) {
        std::string text = ContentFolder::ReadText(content.folder.root / kArena);
        text.replace(text.find("pvp_training_v1"), std::string("pvp_training_v1").size(), id);
        return text.replace(text.find("object_fps_pvp.map.pvp_arena"), std::string("object_fps_pvp.map.pvp_arena").size(), map);
    };
    const std::string second = on("second", "object_fps_pvp.map.pvp_corners"), third = on("third", "object_fps_pvp.map.biome");
    content.folder.Arenas({{"pvp_arena.json", arena}, {"second.json", second}, {"third.json", third}});
    CHECK_MESSAGE(Warned(content.Read({})) == kNever, "[nr-terrains] the first is as it was calculated: " << Warned(content.Read({})));
}

TEST_CASE("world: check: of two maps on one terrain the first has the surface: the other is not asked after, and has no settings") {
    const Checked content;
    Minded(content.folder);
    TwoRooms(content.folder);
    const std::string arena = ContentFolder::ReadText(content.folder.root / kArena);
    std::string other = content.With(kArena, "\"pvp_training_v1\"", "\"other_arena\"").text;
    other.replace(other.find(kScene), std::string(kScene).size(), "scenes/other.json");
    content.folder.Write("scenes/other.json", SceneOf(Chest(801, "12")));
    content.folder.Arenas({{"pvp_arena.json", arena}, {"other.json", other}});
    CHECK_MESSAGE(Warned(content.Read({})).empty(), "[nr-shared] the other's chest");
    const auto answer = PW::AskNavSettings(content.folder.root.string(), PW::SceneKinds(), "maps/other.json");
    REQUIRE((answer && answer->refused));
    CHECK_MESSAGE((answer->settings.empty() && answer->refused->en == "It uses the same terrain as 'pvp_training_v1'. Copy the terrain first"),
                  "[nr-shared] " << answer->refused->en);
    CHECK_FALSE(Settings(content.folder).empty());
    CHECK_MESSAGE(!PW::AskNavSettings(content.folder.root.string(), PW::SceneKinds(), "maps/none.json"), "[nr-shared] one that is not listed");
}

TEST_CASE("world: check: of one without legs, whatever its brain says it has, no route is asked after") {
    const Checked content;
    Minded(content.folder);
    // The route below leads into the next room.
    TwoRooms(content.folder);
    const std::string kind = "characters/hooded_spirit/character.json", text = ContentFolder::ReadText(content.folder.root / kind);
    const std::size_t legs = text.find("\"movement\":");
    REQUIRE(legs != std::string::npos);
    content.folder.Write(kind, std::string(text).erase(legs, text.find('\n', legs) - legs));
    content.folder.Write("brains/stalker.json", R"({"version": 5, "id": "stalker", "think_seconds": 0.1, "hearing": 0, "behaviours": {"patrol": true},
        "sight": {"zones": [{"degrees": 1, "from_metres": 0, "to_metres": 0.1}]}, "states": [
        {"name": "calm", "do": {"action": "stand"}, "to": [{"state": "still", "when": [{"is": "has", "behaviour": "patrol"}]}, {"state": "still", "when": [{"is": "hurt"}]}]},
        {"name": "still", "do": {"action": "stand"}}]})");
    const PW::ContentRead read = content.Read({{kScene, SceneOf(Spirit(701, "") + ", " + Spirit(702, Route({"[12, 0, 8]"}, "back")))}});
    CHECK_MESSAGE(read.content.has_value(), "[mp2-no-legs] it is read: " << Joined(Problems(read)));
    CHECK_MESSAGE(read.warnings.empty(), "[mp2-no-legs]");
}

TEST_CASE("world: check: a scene that is no scene file was checked; behind another file that does not read it was not") {
    const Checked content;
    const PW::ContentRead broken = content.Read({{kScene, "{"}});
    CHECK_MESSAGE(broken.checked == std::vector<std::string>{kScene}, "[pvp-check-checked] a scene that is not JSON");
    REQUIRE(broken.problems.size() == 1);
    CHECK_FALSE(broken.problems[0].what.object.has_value());
    CHECK(broken.problems[0].path == kScene);

    // The rules are read after the scenes: both are said.
    const std::string stages = ContentFolder::ReadText(content.folder.root / "stages" / "stages.json");
    content.folder.Write("stages/stages.json", "{}");
    const PW::ContentRead later = content.Read({{kScene, SceneOf(Extract(601, "0"))}});
    REQUIRE_MESSAGE(later.problems.size() == 2, "[pvp-check-later] the rules' problem is said too");
    CHECK(later.problems[1].path == "stages/stages.json");
    CHECK(later.problems[1].error == content.folder.root.string() + "/stages/stages.json: " + later.problems[1].what.detail);
    CHECK(later.checked == std::vector<std::string>{kScene});
    content.folder.Write("stages/stages.json", stages);

    content.folder.Write("weapons/weapons.json", R"({"version": 1, "weapons": 3})");
    const PW::ContentRead before = content.Read({{kScene, SceneOf("")}});
    CHECK_MESSAGE(before.checked.empty(), "[pvp-check-checked] the weapons did not read: the scene was not reached");
    Same(Unread(before), {std::string(kScene) + " < weapons/weapons.json"}, "a scene not reached");
    REQUIRE(before.problems.size() == 1);
    CHECK_MESSAGE(before.problems[0].path == "weapons/weapons.json", "[pvp-check-path] " << before.problems[0].path);
    // A path of no kind is said whatever else does not read.
    CHECK_MESSAGE(content.Read({{"rules/base.json", "{}"}}).unknown.size() == 1, "[pvp-check-not-scene] behind the weapons");
    CHECK_MESSAGE(before.problems[0].what.detail.find("weapons.json") == std::string::npos, "[pvp-check-path] " << before.problems[0].what.detail);
    // All that is said after the path, and no more.
    CHECK_MESSAGE(before.problems[0].error == content.folder.root.string() + "/weapons/weapons.json: " + before.problems[0].what.detail,
                  "[pvp-check-path] " << before.problems[0].what.detail);
}

#ifdef PVP_EDITOR_CONTRACT  // the editor is in the tree

TEST_CASE("world: check: the contract's requests are read as it says, and an answer is written as its example") {
    const std::filesystem::path contract(PVP_EDITOR_CONTRACT);
    const auto cases = Json::Parse(ContentFolder::ReadText(contract / "cases.json"));
    REQUIRE(cases.has_value());
    std::size_t tried = 0;
    const auto listed = cases.value().Root().AsObject().value().Find("cases")->AsArray();
    for (const auto item : listed.value()) {
        const auto one = item.AsObject().value();
        if (one.Find("format")->AsString().value() != "gyo.check_request") continue;
        const std::string file(one.Find("file")->AsString().value());
        std::string error;
        const bool reads = PW::ParseCheckRequest(ContentFolder::ReadText(contract / file), error).has_value();
        CHECK_MESSAGE(reads == one.Find("reads")->AsBool().value(), "[pvp-check-request] " << file << ": " << error);
        ++tried;
    }
    CHECK(tried >= 3);
    std::string error;
    const auto request = PW::ParseCheckRequest(ContentFolder::ReadText(contract / "check_request.json"), error);
    REQUIRE(request.has_value());
    CHECK(request->content == "/repo/assets/object_fps_pvp");
    CHECK(request->replace == std::vector<PW::CheckRequest::Replaced>{{"scenes/kiriyu_extraction_250m.json", "/work/candidate.json"}});

    // The example's members and values: what the editor reads.
    const auto same = [&](const PW::ContentRead& read, const std::string& file) {
        const auto written = Json::Parse(PW::CheckAnswerText(read));
        const auto example = Json::Parse(ContentFolder::ReadText(contract / file));
        REQUIRE((written.has_value() && example.has_value()));
        const auto text = [](const Json::Document& document) {
            std::string all;
            Json::Writer writer(all);
            Json::WriteValue(writer, document.Root());
            REQUIRE(writer.Finish().has_value());
            return all;
        };
        CHECK_MESSAGE(text(written.value()) == text(example.value()), "[pvp-check-answer] " << file << ": " << text(written.value()));
    };
    const std::string scene = "scenes/kiriyu_extraction_250m.json";
    PW::ContentRead read;
    read.checked = {scene};
    same(read, "check_answer_clean.json");
    read.problems = {
        {.path = scene,
         .what = {.object = 802,
                  .member = "slots",
                  .message = PW::Words{"枠が足りません。ドロップ表から出る数が入りません", "Too few slots for what the loot table can give"},
                  .detail = "object 3 (id 802): kind 'chests': table 'crate_common' can give 6 items, the chest has 4 slots"},
         .error = {}},
        {.path = scene,
         .what = {.object = 601, .member = {}, .message = {}, .detail = "object 0 (id 601): kind 'extracts': size is not three positive numbers"},
         .error = {}}};
    same(read, "check_answer_problems.json");
    read.checked.clear();
    read.problems = {{.path = "loot/loot.json", .what = {.object = {}, .member = {}, .message = {}, .detail = "tables is not an array"}, .error = {}}};
    same(read, "check_answer_not_checked.json");
    read.checked = {scene};
    read.problems.clear();
    read.warnings = {{.path = scene,
                      .what = {.object = 703,
                               .member = "route.points[1].at",
                               .message = PW::Words{"地点 1 から 2 へは歩いて行けません", "It cannot walk from point 1 to 2"},
                               .detail = "route.points[1].at cannot be walked to from the stop before it"},
                      .error = {}}};
    same(read, "check_answer_warnings.json");
}

// D5: what the level editor writes of a monster point, each with every member it can have there (routes.json).
TEST_CASE("world: check: every monster point the contract says the editor writes is read") {
    const Checked content;
    Minded(content.folder);
    const auto examples = Json::Parse(ContentFolder::ReadText(std::filesystem::path(PVP_EDITOR_CONTRACT) / "routes.json"));
    REQUIRE(examples.has_value());
    std::size_t tried = 0;
    const auto listed = examples.value().Root().AsObject().value().Find("cases")->AsArray();
    for (const auto item : listed.value()) {
        const auto one = item.AsObject().value();
        std::string object;
        Json::Writer writer(object);
        Json::WriteValue(writer, *one.Find("object"));
        REQUIRE(writer.Finish().has_value());
        const PW::ContentRead read = content.Read({{kScene, SceneOf(object)}});
        CHECK_MESSAGE((read.content.has_value() && read.problems.empty()), "[mp2-editor] " << one.Find("name")->AsString().value() << ": " << Joined(Problems(read)));
        ++tried;
    }
    CHECK(tried >= 8);
}

TEST_CASE("world: check: each answer the data contract gives as one that reads is written as it says") {
    const auto cases = Json::Parse(ContentFolder::ReadText(std::filesystem::path(PVP_EDITOR_CONTRACT) / "data" / "cases.json"));
    REQUIRE(cases.has_value());
    const auto text = [](const Json::ObjectView& object, const std::string_view name) {
        const auto member = object.Find(name);
        return member ? std::string(member->AsString().value()) : std::string();
    };
    const auto number = [](const Json::ObjectView& object) {
        const auto member = object.Find("object");
        return member ? std::optional(static_cast<std::uint32_t>(member->AsUint64().value())) : std::nullopt;
    };
    const auto paths = [](const Json::ObjectView& answer, const std::string_view name) {
        Paths all;
        if (const auto member = answer.Find(name)) {
            const auto listed = member->AsArray();
            for (const auto path : listed.value()) all.emplace_back(path.AsString().value());
        }
        return all;
    };
    const auto written = [](const Json::Value& value) {
        std::string all;
        Json::Writer writer(all);
        Json::WriteValue(writer, value);
        REQUIRE(writer.Finish().has_value());
        return all;
    };
    std::size_t tried = 0;
    const auto answers = cases.value().Root().AsObject().value().Find("answers")->AsArray();
    for (const auto item : answers.value()) {
        const auto one = item.AsObject().value();
        if (!one.Find("reads")->AsBool().value()) continue;
        const auto answer = one.Find("text")->AsObject().value();
        PW::ContentRead read;
        read.checked = paths(answer, "checked");
        read.unlisted = paths(answer, "unlisted");
        const auto problems = answer.Find("problems")->AsArray();
        for (const auto each : problems.value()) {
            const auto problem = each.AsObject().value();
            read.problems.push_back({.path = text(problem, "path"),
                                     .what = {.object = number(problem), .member = text(problem, "member"), .detail = text(problem, "detail")},
                                     .error = {}});
        }
        if (const auto unread = answer.Find("unread")) {
            const auto waiting = unread->AsArray();
            for (const auto each : waiting.value()) {
                const auto file = each.AsObject().value();
                read.unread.push_back({.path = text(file, "path"), .object = number(file), .because = text(file, "because")});
            }
        }
        const auto game = Json::Parse(PW::CheckAnswerText(read));
        REQUIRE(game.has_value());
        CHECK_MESSAGE(written(game.value().Root()) == written(*one.Find("text")), "[pvp-check-answer] " << text(one, "why"));
        ++tried;
    }
    CHECK(tried >= 7);
}

#endif

TEST_CASE("world: check: what an object is bound to is said of it: with the others' while it is read, then over the whole scene") {
    const Checked content;
    const auto lever = [](const std::uint32_t id, const std::string& on) {
        return R"({"id": )" + std::to_string(id) + R"(, "set": "switches", "data": {"at": [1, 0, 1], "yaw": 0, "size": [1, 1, 1], "color": [0, 0, 0],
            "color_on": [0, 1, 0], "starts_on": false}, "on": )" + on + "}";
    };
    const auto said = [&](const std::string& objects) { return content.Read({{kScene, SceneOf(objects)}}).problems; };
    const std::string nowhere = lever(1001, R"({"turned_on": [{"target": 99, "action": "open"}]})");
    const auto alone = said(nowhere);
    REQUIRE_MESSAGE(alone.size() == 1, "[pvp-check-bound] " << alone.size() << " problems");
    CHECK_MESSAGE((alone[0].what.object == 1001 && alone[0].what.member == "on.turned_on[0].target"), "[pvp-check-bound] " << alone[0].what.member);
    CHECK_MESSAGE(alone[0].what.detail == "object 0 (id 1001): kind 'switches': on.turned_on[0].target: no object 99", "[pvp-check-bound] " << alone[0].what.detail);
    CHECK_MESSAGE((alone[0].what.message && !alone[0].what.message->ja.empty() && !alone[0].what.message->en.empty()), "[pvp-check-bound] the editor's words");
    const auto both = said(nowhere + ", " + lever(1002, R"({"opened": []})") + ", " + Extract(601, "0"));
    REQUIRE_MESSAGE(both.size() == 2, "[pvp-check-bound] " << both.size() << " problems");
    CHECK_MESSAGE((both[0].what.object == 1002 && both[0].what.member == "on.opened"), "[pvp-check-bound] " << both[0].what.detail);
    CHECK(both[1].what.object == 601);
}
