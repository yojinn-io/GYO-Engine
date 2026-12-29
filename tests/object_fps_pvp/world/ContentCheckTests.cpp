// What the level editor is answered of a scene it has not saved yet (object_fps_pvp/world/ContentCheck.hpp; tools-level-objects
// declaration 4, judgments K-5 and K-6), on a copy of the shipped content. The files the two sides exchange are the
// contract's (tests/editor/contract), which the editor's tests read too. How the program ends is
// object_fps_pvp.check's to say.
#include <doctest/doctest.h>

#include "SceneFieldSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/ContentCheck.hpp"

#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <filesystem>
#include <map>
#include <optional>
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
    [[nodiscard]] PW::ContentRead Read(const std::map<std::string, std::string>& replaced) const {
        return PW::ReadGameContent(folder.root.string(), PW::SceneKinds(), replaced);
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

    for (const std::string path : {"loot/loot.json", "scenes/safehouse_team.json"}) {
        const PW::ContentRead other = content.Read({{path, SceneOf("")}});
        CHECK_MESSAGE(other.notScenes == std::vector<std::string>{path}, "[pvp-check-not-scene] " << path);
        CHECK_FALSE(other.content.has_value());
    }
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
    CHECK(later.checked == std::vector<std::string>{kScene});
    content.folder.Write("stages/stages.json", stages);

    content.folder.Write("loot/loot.json", R"({"version": 1, "tables": 3})");
    const PW::ContentRead before = content.Read({{kScene, SceneOf("")}});
    CHECK_MESSAGE(before.checked.empty(), "[pvp-check-checked] the loot tables did not read: the scene was not reached");
    REQUIRE(before.problems.size() == 1);
    CHECK_MESSAGE(before.problems[0].path == "loot/loot.json", "[pvp-check-path] " << before.problems[0].path);
    // A path that is no arena's scene is said before what else does not read.
    CHECK_MESSAGE(content.Read({{"weapons/weapons.json", "{}"}}).notScenes.size() == 1, "[pvp-check-not-scene] behind the loot tables");
    CHECK_MESSAGE(before.problems[0].what.detail.find("loot.json") == std::string::npos, "[pvp-check-path] " << before.problems[0].what.detail);
    // All that is said after the path, and no more.
    CHECK_MESSAGE(before.problems[0].error == content.folder.root.string() + "/loot/loot.json: " + before.problems[0].what.detail,
                  "[pvp-check-path] " << before.problems[0].what.detail);

    // While an arena does not read, which files are scenes is not known: the arena is what is said.
    content.folder.Arenas({{"pvp_arena.json", "{}"}});
    const PW::ContentRead unknown = content.Read({{kScene, SceneOf("")}});
    CHECK_MESSAGE(unknown.notScenes.empty(), "[pvp-check-not-scene] a scene whose arena does not read");
    REQUIRE(unknown.problems.size() == 1);
    CHECK_MESSAGE(unknown.problems[0].path == "maps/pvp_arena.json", "[pvp-check-path] " << unknown.problems[0].path);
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
    CHECK(request->replace == std::map<std::string, std::string>{{"scenes/kiriyu_extraction_250m.json", "/work/candidate.json"}});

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
