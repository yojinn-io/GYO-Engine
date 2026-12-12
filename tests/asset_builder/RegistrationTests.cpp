// Registering an asset in a content root: which catalog the entry goes to and what is refused (PlanRegistration), and
// the catalog text edited so that only that entry changes (EditCatalogText). C2 to C7 and E1, E3, E4 are master's
// tests/framework/CatalogStructureTests.cpp; the content-level cases are new (a content root lists several catalogs).
#include "TestSupport.hpp"

#include "asset_builder/Registration.hpp"

#include "engine/asset/Catalog.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace asset_builder;
using namespace asset_builder_tests;
namespace Asset = GYO::Engine::Asset;

namespace {

constexpr const char* kCatalog = R"({
  "version": 1,
  "assets": [
    { "id": "game.text.settings", "type": "text", "path": "settings.json" },
    { "id": "game.audio.shot",
      "type": "sound", "path": "audio/shot.wav" },

    { "id": "game.font.ui", "type": "font", "path": "fonts/ui.ttf" }
  ]
}
)";

// A content root in memory: content.json lists the catalogs in order.
Asset::Content ContentOf(const std::vector<std::pair<std::string, std::string>>& catalogs) {
    Asset::Content content;
    for (const auto& [name, text] : catalogs) {
        auto catalog = Asset::ParseCatalog(text);
        REQUIRE(catalog.has_value());
        content.manifest.catalogs.push_back(name);
        content.catalogs.push_back(std::move(catalog).value());
    }
    return content;
}

RegistrationRequest Request(std::string id, std::string type, std::string path,
                            std::optional<std::string> catalog = std::nullopt) {
    return {std::move(id), std::move(type), std::move(path), std::move(catalog)};
}

struct Registered final {
    RegistrationPlan plan;
    std::string text;
};

// One catalog: the plan for it and the edited text.
Registered Register(const std::string_view text, const RegistrationRequest& request) {
    const auto plan = PlanRegistration(ContentOf({{"catalog.json", std::string(text)}}), request);
    REQUIRE(plan.has_value());
    auto edited = EditCatalogText(text, request);
    REQUIRE(edited.has_value());
    return {*plan, std::move(edited).value()};
}

ErrorCode Refusal(const Asset::Content& content, const RegistrationRequest& request) {
    const auto plan = PlanRegistration(content, request);
    REQUIRE_FALSE(plan.has_value());
    return plan.error().code;
}

ErrorCode Refusal(const std::string_view text, const RegistrationRequest& request) {
    return Refusal(ContentOf({{"catalog.json", std::string(text)}}), request);
}

std::string Replaced(std::string text, const std::string_view from, const std::string_view to) {
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    text.replace(at, from.size(), to);
    return text;
}

} // namespace

TEST_CASE("C2: a new entry follows the last one and every other byte stays") {
    const Registered added = Register(kCatalog, Request("game.audio.reload", "sound", "audio/reload.wav"));
    CHECK_FALSE(added.plan.update);
    CHECK_FALSE(added.plan.previousPath.has_value());
    CHECK(added.text == Replaced(kCatalog, "\"fonts/ui.ttf\" }",
                                 "\"fonts/ui.ttf\" },\n    {\"id\": \"game.audio.reload\", \"type\": \"sound\", "
                                 "\"path\": \"audio/reload.wav\"}"));
}

TEST_CASE("C3: an existing entry changes only its path value, with its previous path") {
    const Registered moved = Register(kCatalog, Request("game.audio.shot", "sound", "audio/shot_v2.wav"));
    CHECK(moved.plan.update);
    CHECK(moved.plan.previousPath == std::optional<std::string>("audio/shot.wav"));
    // Only the path value changes; the entry keeps its two-line layout.
    CHECK(moved.text == Replaced(kCatalog, "\"audio/shot.wav\"", "\"audio/shot_v2.wav\""));

    const Registered same = Register(kCatalog, Request("game.audio.shot", "sound", "audio/shot.wav"));
    CHECK_FALSE(same.plan.previousPath.has_value());
    CHECK(same.text == kCatalog);
}

TEST_CASE("C4: an empty assets array gets the entry on its own line") {
    const Registered added = Register("{\n  \"version\": 1,\n  \"assets\": []\n}\n", Request("a.b", "sound", "b.wav"));
    CHECK(added.text ==
          "{\n  \"version\": 1,\n  \"assets\": [\n    {\"id\": \"a.b\", \"type\": \"sound\", \"path\": \"b.wav\"}\n  ]\n}\n");
}

TEST_CASE("C5: another type for a registered id and a path registered under another id are refused") {
    CHECK(Refusal(kCatalog, Request("game.text.settings", "sound", "settings.json")) == ErrorCode::InvalidRegistration);
    CHECK(Refusal(kCatalog, Request("game.audio.new", "sound", "fonts/ui.ttf")) == ErrorCode::InvalidRegistration);
}

TEST_CASE("C6: an entry the catalog rules refuse is not registered, and a text that is no catalog is not edited") {
    CHECK(Refusal(kCatalog, Request("", "sound", "x.wav")) == ErrorCode::InvalidRegistration);
    CHECK(Refusal(kCatalog, Request("game.audio.new", "", "x.wav")) == ErrorCode::InvalidRegistration);
    // The id's form (rule (A) 4 of asset's catalog): ASCII [a-z0-9._-], 1 to 128 characters.
    for (const std::string& id : {std::string("Game.audio.new"), std::string("game/audio"), std::string("game audio"),
                                 std::string(129, 'a')}) {
        CAPTURE(id);
        CHECK(Refusal(kCatalog, Request(id, "sound", "x.wav")) == ErrorCode::InvalidRegistration);
    }
    for (const char* path : {"", "/abs.wav", "a/../b.wav", "./a.wav", "a//b.wav", "a\\b.wav", "C:/a.wav", "content.json",
                             "a\n.wav"}) {
        CAPTURE(path);
        CHECK(Refusal(kCatalog, Request("game.audio.new", "sound", path)) == ErrorCode::InvalidRegistration);
    }
    for (const char* text : {R"({"version": 2, "assets": []})", "not json"}) {
        CAPTURE(text);
        const auto edited = EditCatalogText(text, Request("a", "sound", "a.wav"));
        REQUIRE_FALSE(edited.has_value());
        CHECK(edited.error().code == ErrorCode::InvalidCatalog);
    }
}

TEST_CASE("C7: the plan places the entry by its id") {
    const Asset::Content content = ContentOf(
        {{"catalog.json", R"({"version": 1, "assets": [{"id": "a", "type": "text", "path": "a.txt"},
                                                     {"id": "b", "type": "text", "path": "b.txt"}]})"}});
    const auto update = PlanRegistration(content, Request("b", "text", "c.txt"));
    REQUIRE(update.has_value());
    CHECK(update->catalog == 0);
    CHECK(update->update);
    CHECK(update->previousPath == std::optional<std::string>("b.txt"));
    const auto add = PlanRegistration(content, Request("c", "text", "c.txt"));
    REQUIRE(add.has_value());
    CHECK_FALSE(add->update);
}

// An update keeps the entry's other fields: the catalog keeps members it does not know as written.
TEST_CASE("E1: updating an entry changes only its path value") {
    constexpr const char* catalog = R"({
  "version": 1,
  "assets": [
    { "id": "fixture", "type": "custom.designer-data", "path": "data.txt", "author": "fixture",
      "meta": { "path": "nested/keep.txt", "type": "keep" } },
    { "id": "other", "type": "text", "path": "other.txt" }
  ]
}
)";
    const Registered moved = Register(catalog, Request("fixture", "custom.designer-data", "data/v2 \"q\".txt"));
    CHECK(moved.plan.update);
    CHECK(moved.plan.previousPath == std::optional<std::string>("data.txt"));
    CHECK(moved.text == Replaced(catalog, "\"data.txt\"", R"("data/v2 \"q\".txt")"));
}

TEST_CASE("E3: the asset contract's metadata case keeps its metadata through an update") {
    // asset's own contract case, written by hand with members asset does not know.
    const std::string text = ReadText(GYO_ASSET_CONTRACT_CATALOG);
    const Registered moved = Register(text, Request("sample.readme", "text", "docs/readme2.txt"));
    CHECK(moved.text == Replaced(text, R"("path": "docs/readme.txt")", R"("path": "docs/readme2.txt")"));
    const auto reread = Asset::ParseCatalog(moved.text);
    REQUIRE(reread.has_value());
    CHECK_FALSE(reread->extra.empty());
    CHECK_FALSE(reread->assets.at(0).extra.empty());
}

TEST_CASE("E4: a nested member named like path before the entry's own is left alone") {
    constexpr const char* catalog =
        R"({"version": 1, "assets": [{"meta": {"type": "keep", "path": "keep.txt"}, "id": "a", "type": "text", "path": "a.txt"}]})";
    const Registered moved = Register(catalog, Request("a", "text", "b.txt"));
    CHECK(moved.text ==
          R"({"version": 1, "assets": [{"meta": {"type": "keep", "path": "keep.txt"}, "id": "a", "type": "text", "path": "b.txt"}]})");
}

TEST_CASE("A new line follows the text's line ending and indentation, and an unchanged path leaves the text") {
    const Registered crlf = Register("{\r\n  \"version\": 1,\r\n  \"assets\": [\r\n    {\"id\": \"a\", \"type\": \"sound\", "
                                     "\"path\": \"a.wav\"}\r\n  ]\r\n}\r\n",
                                     Request("b", "sound", "b.wav"));
    CHECK(crlf.text == "{\r\n  \"version\": 1,\r\n  \"assets\": [\r\n    {\"id\": \"a\", \"type\": \"sound\", \"path\": \"a.wav\"},"
                       "\r\n    {\"id\": \"b\", \"type\": \"sound\", \"path\": \"b.wav\"}\r\n  ]\r\n}\r\n");
    const Registered tabs = Register("{\n\t\"version\": 1,\n\t\"assets\": []\n}\n", Request("a", "sound", "a.wav"));
    CHECK(tabs.text == "{\n\t\"version\": 1,\n\t\"assets\": [\n\t\t{\"id\": \"a\", \"type\": \"sound\", \"path\": \"a.wav\"}\n\t]\n}\n");
    // The path written with an escape is the same path: nothing to change.
    constexpr const char* escaped = R"({"version": 1, "assets": [{"id": "a", "type": "sound", "path": "s\/a.wav"}]})";
    const Registered same = Register(escaped, Request("a", "sound", "s/a.wav"));
    CHECK(same.plan.update);
    CHECK(same.text == escaped);
}

// A one-line catalog: the new entry gets a line of its own, one level in.
TEST_CASE("Only the top-level assets array is the one edited") {
    constexpr const char* catalog =
        R"({"version": 1, "note": "\"assets\": [", "meta": {"assets": [{"id": "x"}]}, "assets": [{"id": "a", "type": "text", "path": "a.txt"}]})";
    const Registered added = Register(catalog, Request("b", "text", "b.txt"));
    CHECK(added.text == Replaced(catalog, R"("path": "a.txt"})", R"("path": "a.txt"},)"
                                                                   "\n  "
                                                                   R"({"id": "b", "type": "text", "path": "b.txt"})"));
}

TEST_CASE("A new id goes to the catalog named, or to the first one content.json lists") {
    const Asset::Content content =
        ContentOf({{"base.json", R"({"version": 1, "assets": [{"id": "a", "type": "sound", "path": "a.wav"}]})"},
                   {"audio.json", R"({"version": 1, "assets": []})"}});
    const auto first = PlanRegistration(content, Request("n", "sound", "n.wav"));
    REQUIRE(first.has_value());
    CHECK(first->catalog == 0);
    CHECK_FALSE(first->update);
    const auto named = PlanRegistration(content, Request("n", "sound", "n.wav", "audio.json"));
    REQUIRE(named.has_value());
    CHECK(named->catalog == 1);
    CHECK_FALSE(named->update);
    CHECK(Refusal(content, Request("n", "sound", "n.wav", "other.json")) == ErrorCode::InvalidRegistration);
}

TEST_CASE("A registered id stays in its catalog, and another catalog named for it is refused") {
    const Asset::Content content =
        ContentOf({{"base.json", R"({"version": 1, "assets": [{"id": "a", "type": "sound", "path": "a.wav"}]})"},
                   {"audio.json", R"({"version": 1, "assets": [{"id": "b", "type": "sound", "path": "b.wav"}]})"}});
    const auto kept = PlanRegistration(content, Request("b", "sound", "b2.wav"));
    REQUIRE(kept.has_value());
    CHECK(kept->catalog == 1);
    CHECK(kept->update);
    CHECK(kept->previousPath == std::optional<std::string>("b.wav"));
    const auto same = PlanRegistration(content, Request("b", "sound", "b2.wav", "audio.json"));
    REQUIRE(same.has_value());
    CHECK(same->catalog == 1);
    CHECK(Refusal(content, Request("b", "sound", "b2.wav", "base.json")) == ErrorCode::InvalidRegistration);
}

TEST_CASE("Another type and a taken path are refused across every catalog of the content") {
    const Asset::Content content =
        ContentOf({{"base.json", R"({"version": 1, "assets": [{"id": "t", "type": "text", "path": "t.txt"}]})"},
                   {"audio.json", R"({"version": 1, "assets": [{"id": "b", "type": "sound", "path": "b.wav"}]})"}});
    CHECK(Refusal(content, Request("t", "sound", "t.wav")) == ErrorCode::InvalidRegistration);
    CHECK(Refusal(content, Request("n", "sound", "b.wav")) == ErrorCode::InvalidRegistration);
    CHECK(Refusal(content, Request("n", "sound", "b.wav", "base.json")) == ErrorCode::InvalidRegistration);
    CHECK(Refusal(ContentOf({}), Request("n", "sound", "n.wav")) == ErrorCode::InvalidRegistration);
}

TEST_CASE("Several entries in one edit: each as alone, in order, every other byte as it was") {
    const std::vector<RegistrationRequest> requests{Request("game.text.a", "text", "a.json"),
                                                    Request("game.audio.shot", "sound", "audio/shot_v2.wav"),
                                                    Request("game.text.b", "text", "b.json")};
    auto edited = EditCatalogText(kCatalog, requests);
    REQUIRE(edited.has_value());
    std::string expected = Replaced(kCatalog, "\"audio/shot.wav\"", "\"audio/shot_v2.wav\"");
    expected = Replaced(expected, "\"fonts/ui.ttf\" }",
                        "\"fonts/ui.ttf\" },\n    {\"id\": \"game.text.a\", \"type\": \"text\", \"path\": \"a.json\"},\n"
                        "    {\"id\": \"game.text.b\", \"type\": \"text\", \"path\": \"b.json\"}");
    CHECK(*edited == expected);
    auto catalog = Asset::ParseCatalog(kCatalog);
    REQUIRE(catalog.has_value());
    auto reread = Asset::ParseCatalog(*edited);
    REQUIRE(reread.has_value());
    CHECK(*reread == PlannedCatalog(*catalog, requests));
    CHECK(reread->assets.size() == 5);
}

TEST_CASE("Settings: a new entry is written with them, a registered one gets them in place of its own") {
    RegistrationRequest added = Request("game.model.gun", "model", "models/gun.fbx");
    added.settings = R"({"meshes":false})";
    const Registered withSettings = Register(kCatalog, added);
    CHECK(withSettings.text == Replaced(kCatalog, "\"fonts/ui.ttf\" }",
                                        "\"fonts/ui.ttf\" },\n    {\"id\": \"game.model.gun\", \"type\": \"model\", "
                                        "\"path\": \"models/gun.fbx\", \"settings\": {\"meshes\":false}}"));

    constexpr std::string_view kWithSettings = R"({"version": 1, "assets": [
  {"id": "m", "type": "model", "path": "m.fbx", "settings": {"meshes": false, "textures": false}},
  {"id": "n", "type": "model", "path": "n.fbx"}
]}
)";
    RegistrationRequest replaced = Request("m", "model", "m.fbx");
    replaced.settings = R"({"tangents":false})";
    const Registered changed = Register(kWithSettings, replaced);
    CHECK(changed.text == Replaced(std::string(kWithSettings), R"({"meshes": false, "textures": false})", R"({"tangents":false})"));

    RegistrationRequest given = Request("n", "model", "n2.fbx");
    given.settings = R"({"meshes":false})";
    const Registered inserted = Register(kWithSettings, given);
    CHECK(inserted.text == Replaced(std::string(kWithSettings), R"("path": "n.fbx")",
                                    R"("path": "n2.fbx", "settings": {"meshes":false})"));

    // Settings equal to the entry's own leave the text as it is.
    RegistrationRequest same = Request("m", "model", "m.fbx");
    same.settings = R"({"meshes":false,"textures":false})";
    CHECK(Register(kWithSettings, same).text == kWithSettings);
}

TEST_CASE("Settings that are not a compact JSON object are refused") {
    const auto compact = CompactSettings(R"({ "meshes" : false })");
    REQUIRE(compact.has_value());
    CHECK(*compact == R"({"meshes":false})");
    const auto number = CompactSettings(R"({"gain": 1.50})");
    REQUIRE(number.has_value());
    CHECK(*number == R"({"gain":1.50})"); // numbers as written
    CHECK(CompactSettings("[]").error().code == ErrorCode::InvalidRegistration);
    CHECK(CompactSettings("{").error().code == ErrorCode::InvalidRegistration);
    RegistrationRequest spaced = Request("game.model.gun", "model", "gun.fbx");
    spaced.settings = R"({ "meshes": false })";
    CHECK(Refusal(kCatalog, spaced) == ErrorCode::InvalidRegistration);
}
