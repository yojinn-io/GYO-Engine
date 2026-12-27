// Registering an asset in a content root: which catalog the entry goes to and what is refused (PlanRegistration), the
// catalog after it as data (PlannedCatalog), and that catalog written whole by asset in the Lines layout. C2 to C7, E1
// and E3 come from master's tests/framework/CatalogStructureTests.cpp, which edited the text in place; the content-level
// cases are new (a content root lists several catalogs).
#include "TestSupport.hpp"

#include "asset_builder/CatalogEdits.hpp"
#include "asset_builder/Registration.hpp"

#include "engine/asset/Catalog.hpp"

#include <filesystem>
#include <optional>
#include <span>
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

constexpr const char* kLines = "{\n"
                               "  \"version\": 1,\n"
                               "  \"assets\": [\n"
                               "    {\"id\": \"game.text.settings\", \"type\": \"text\", \"path\": \"settings.json\"},\n"
                               "    {\"id\": \"game.audio.shot\", \"type\": \"sound\", \"path\": \"audio/shot.wav\"},\n"
                               "    {\"id\": \"game.font.ui\", \"type\": \"font\", \"path\": \"fonts/ui.ttf\"}\n"
                               "  ]\n"
                               "}\n";

// A Lines text with that line before the closing of the assets array.
std::string Appended(const std::string_view line) {
    return Replaced(kLines, "\"fonts/ui.ttf\"}\n", "\"fonts/ui.ttf\"},\n    " + std::string(line) + "\n");
}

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
    Asset::Catalog catalog; // PlannedCatalog of what the text read as
    std::string text;       // that catalog as asset writes it for the content root
};

// One catalog: the plan for it, the catalog after the request, and its text.
Registered Register(const std::string_view text, const RegistrationRequest& request) {
    const auto plan = PlanRegistration(ContentOf({{"catalog.json", std::string(text)}}), request);
    REQUIRE(plan.has_value());
    auto read = Asset::ParseCatalog(text);
    REQUIRE(read.has_value());
    Asset::Catalog planned = PlannedCatalog(*read, request);
    auto written = Asset::WriteCatalog(planned, Asset::CatalogLayout::Lines);
    REQUIRE(written.has_value());
    return {*plan, std::move(planned), std::move(written).value()};
}

// What asset reads the catalog as.
Asset::Catalog Read(const std::string_view text) {
    auto catalog = Asset::ParseCatalog(text);
    REQUIRE(catalog.has_value());
    return std::move(catalog).value();
}

ErrorCode Refusal(const Asset::Content& content, const RegistrationRequest& request) {
    const auto plan = PlanRegistration(content, request);
    REQUIRE_FALSE(plan.has_value());
    return plan.error().code;
}

ErrorCode Refusal(const std::string_view text, const RegistrationRequest& request) {
    return Refusal(ContentOf({{"catalog.json", std::string(text)}}), request);
}

} // namespace

TEST_CASE("C2: a new entry follows the last one, and a hand-laid-out catalog is written whole in the Lines layout") {
    const Registered added = Register(kCatalog, Request("game.audio.reload", "sound", "audio/reload.wav"));
    CHECK_FALSE(added.plan.update);
    CHECK_FALSE(added.plan.previousPath.has_value());
    // kCatalog's spaces inside the braces, its two-line entry and its blank line are not kept.
    CHECK(added.text == Appended(R"({"id": "game.audio.reload", "type": "sound", "path": "audio/reload.wav"})"));
    // A catalog already in the Lines layout gets one more line and nothing else.
    CHECK(Register(kLines, Request("game.audio.reload", "sound", "audio/reload.wav")).text == added.text);
}

TEST_CASE("C3: an existing entry changes only its path, with its previous path") {
    const Registered moved = Register(kLines, Request("game.audio.shot", "sound", "audio/shot_v2.wav"));
    CHECK(moved.plan.update);
    CHECK(moved.plan.previousPath == std::optional<std::string>("audio/shot.wav"));
    CHECK(moved.text == Replaced(kLines, "\"audio/shot.wav\"", "\"audio/shot_v2.wav\""));

    // The same path: the catalog is the one read, so nothing is written (PlanCatalogEdits leaves its file alone).
    const Registered same = Register(kCatalog, Request("game.audio.shot", "sound", "audio/shot.wav"));
    CHECK_FALSE(same.plan.previousPath.has_value());
    CHECK(same.catalog == Read(kCatalog));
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

TEST_CASE("C6: an entry the catalog rules refuse is not registered") {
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
TEST_CASE("E1: updating an entry changes only its path") {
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
    Asset::Catalog expected = Read(catalog);
    expected.assets[0].path = "data/v2 \"q\".txt";
    CHECK(moved.catalog == expected);
    CHECK(moved.text == "{\n  \"version\": 1,\n  \"assets\": [\n"
                        R"(    {"id": "fixture", "type": "custom.designer-data", "path": "data/v2 \"q\".txt", )"
                        R"("author": "fixture", "meta": {"path": "nested/keep.txt", "type": "keep"}},)"
                        "\n"
                        R"(    {"id": "other", "type": "text", "path": "other.txt"})"
                        "\n  ]\n}\n");
    CHECK(Read(moved.text) == expected);
}

TEST_CASE("E3: the asset contract's metadata case keeps its metadata through an update") {
    // asset's own contract case, written by hand with members asset does not know.
    const std::string text = ReadText(GYO_ASSET_CONTRACT_CATALOG);
    const Registered moved = Register(text, Request("sample.readme", "text", "docs/readme2.txt"));
    const Asset::Catalog reread = Read(moved.text);
    CHECK(reread == moved.catalog);
    CHECK(reread.assets.at(0).path == "docs/readme2.txt");
    CHECK(reread.extra == Read(text).extra);
    CHECK(reread.assets.at(0).extra == Read(text).assets.at(0).extra);
    CHECK_FALSE(reread.extra.empty());
    CHECK_FALSE(reread.assets.at(0).extra.empty());
}

TEST_CASE("Any line ending and indentation is written as the Lines layout, and an escaped path is the same path") {
    const std::string expected = "{\n  \"version\": 1,\n  \"assets\": [\n    {\"id\": \"a\", \"type\": \"sound\", \"path\": \"a.wav\"},"
                                 "\n    {\"id\": \"b\", \"type\": \"sound\", \"path\": \"b.wav\"}\n  ]\n}\n";
    const Registered crlf = Register("{\r\n  \"version\": 1,\r\n  \"assets\": [\r\n    {\"id\": \"a\", \"type\": \"sound\", "
                                     "\"path\": \"a.wav\"}\r\n  ]\r\n}\r\n",
                                     Request("b", "sound", "b.wav"));
    CHECK(crlf.text == expected);
    const Registered tabs = Register("{\n\t\"version\": 1,\n\t\"assets\": [\n\t\t{\"id\": \"a\", \"type\": \"sound\", "
                                     "\"path\": \"a.wav\"}\n\t]\n}\n",
                                     Request("b", "sound", "b.wav"));
    CHECK(tabs.text == expected);
    // The path written with an escape is the same path: nothing to change.
    constexpr const char* escaped = R"({"version": 1, "assets": [{"id": "a", "type": "sound", "path": "s\/a.wav"}]})";
    const Registered same = Register(escaped, Request("a", "sound", "s/a.wav"));
    CHECK(same.plan.update);
    CHECK(same.catalog == Read(escaped));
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

TEST_CASE("Several entries in one edit: each as alone, in order") {
    const std::vector<RegistrationRequest> requests{Request("game.text.a", "text", "a.json"),
                                                    Request("game.audio.shot", "sound", "audio/shot_v2.wav"),
                                                    Request("game.text.b", "text", "b.json")};
    const Asset::Catalog planned = PlannedCatalog(Read(kLines), requests);
    auto written = Asset::WriteCatalog(planned, Asset::CatalogLayout::Lines);
    REQUIRE(written.has_value());
    std::string expected = Replaced(kLines, "\"audio/shot.wav\"", "\"audio/shot_v2.wav\"");
    expected = Replaced(expected, "\"fonts/ui.ttf\"}\n",
                        "\"fonts/ui.ttf\"},\n    {\"id\": \"game.text.a\", \"type\": \"text\", \"path\": \"a.json\"},\n"
                        "    {\"id\": \"game.text.b\", \"type\": \"text\", \"path\": \"b.json\"}\n");
    CHECK(*written == expected);
    CHECK(planned.assets.size() == 5);
}

TEST_CASE("Settings: a new entry is written with them, a registered one gets them in place of its own") {
    RegistrationRequest added = Request("game.model.gun", "model", "models/gun.fbx");
    added.settings = R"({"meshes":false})";
    const Registered withSettings = Register(kLines, added);
    CHECK(withSettings.text ==
          Appended(R"({"id": "game.model.gun", "type": "model", "path": "models/gun.fbx", "settings": {"meshes": false}})"));

    constexpr std::string_view kWithSettings = R"({"version": 1, "assets": [
  {"id": "m", "type": "model", "path": "m.fbx", "settings": {"meshes": false, "textures": false}},
  {"id": "n", "type": "model", "path": "n.fbx"}
]}
)";
    RegistrationRequest replaced = Request("m", "model", "m.fbx");
    replaced.settings = R"({"tangents":false})";
    const Registered changed = Register(kWithSettings, replaced);
    CHECK(changed.catalog.assets[0].settings == std::optional<std::string>(R"({"tangents":false})"));
    CHECK(changed.catalog.assets[1] == Read(kWithSettings).assets[1]);

    RegistrationRequest given = Request("n", "model", "n2.fbx");
    given.settings = R"({"meshes":false})";
    const Registered inserted = Register(kWithSettings, given);
    CHECK(inserted.text == "{\n  \"version\": 1,\n  \"assets\": [\n"
                           R"(    {"id": "m", "type": "model", "path": "m.fbx", "settings": {"meshes": false, "textures": false}},)"
                           "\n"
                           R"(    {"id": "n", "type": "model", "path": "n2.fbx", "settings": {"meshes": false}})"
                           "\n  ]\n}\n");

    // Settings equal to the entry's own leave the catalog as it is.
    RegistrationRequest same = Request("m", "model", "m.fbx");
    same.settings = R"({"meshes":false,"textures":false})";
    CHECK(Register(kWithSettings, same).catalog == Read(kWithSettings));
}

TEST_CASE("Entries added and taken out again leave the catalog's bytes as they were") {
    const Asset::Content content = ContentOf({{"a.json", kLines}, {"b.json", R"({"version": 1, "assets": []})"}});
    const std::vector<RegistrationRequest> two{Request("game.loot.inn", "text", "loot/inn.json"),
                                               Request("game.loot.attic", "text", "loot/attic.json")};
    const auto added = PlanCatalogEdits(content, two);
    REQUIRE(added.has_value());
    CHECK(added->registrations.size() == 2);
    REQUIRE(added->edits.size() == 1); // the catalog nothing goes to has no edit
    CHECK(added->edits[0].contentPath == "a.json");
    CHECK(added->edits[0].text == Appended("{\"id\": \"game.loot.inn\", \"type\": \"text\", \"path\": \"loot/inn.json\"},\n"
                                           "    {\"id\": \"game.loot.attic\", \"type\": \"text\", \"path\": \"loot/attic.json\"}"));
    CHECK(Read(added->edits[0].text) == added->planned.catalogs[0]);

    const std::vector<std::string> ids{"game.loot.inn", "game.loot.attic", "game.loot.nobody"};
    const auto removed = PlanCatalogEdits(added->planned, {}, ids);
    REQUIRE(removed.has_value());
    REQUIRE(removed->edits.size() == 1);
    CHECK(removed->edits[0].text == kLines);
    CHECK(removed->planned == content);

    // Taken out and registered again at once: under the id and the path that were free.
    const auto again = PlanCatalogEdits(added->planned, std::span(two).subspan(1), std::span(ids).first(1));
    REQUIRE(again.has_value());
    REQUIRE(again->edits.size() == 1);
    CHECK(again->edits[0].text == Appended("{\"id\": \"game.loot.attic\", \"type\": \"text\", \"path\": \"loot/attic.json\"}"));

    // One to each catalog: an edit each, in content.json's order.
    std::vector<RegistrationRequest> apart = two;
    apart[0].catalog = "b.json";
    const auto both = PlanCatalogEdits(content, apart);
    REQUIRE(both.has_value());
    REQUIRE(both->edits.size() == 2);
    CHECK(both->edits[0].contentPath == "a.json");
    CHECK(both->edits[1].contentPath == "b.json");
    CHECK(Read(both->edits[1].text).assets[0].id.Text() == "game.loot.inn");

    // An id someone else took is seen in the plan: it had another path.
    const std::vector<RegistrationRequest> elsewhere{Request("game.loot.inn", "text", "loot/upstairs/inn.json")};
    const auto theirs = PlanCatalogEdits(added->planned, elsewhere);
    REQUIRE(theirs.has_value());
    CHECK(theirs->registrations[0].previousPath == std::optional<std::string>("loot/inn.json"));
    const auto own = PlanCatalogEdits(added->planned, two);
    REQUIRE(own.has_value());
    CHECK(own->registrations[0].update);
    CHECK_FALSE(own->registrations[0].previousPath.has_value());

    // Nothing to do is no edit, and one request that is refused refuses them all.
    CHECK(PlanCatalogEdits(content, {})->edits.empty());
    const std::vector<RegistrationRequest> onePath{two[0], Request("game.loot.other", "text", "loot/inn.json")};
    CHECK(PlanCatalogEdits(content, onePath).error().code == ErrorCode::InvalidRegistration);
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

// The content roots kept in the repository, whichever games there are: read and written again, every file is the
// same bytes, so the first registration in one adds its line and nothing else.
TEST_CASE("The repository's content roots write back byte for byte in the Lines layout") {
    std::size_t roots = 0;
    for (const auto& directory : std::filesystem::directory_iterator(GYO_REPOSITORY_ASSETS)) {
        if (!std::filesystem::is_regular_file(directory.path() / "content.json")) continue;
        CAPTURE(Utf8(directory.path()));
        ++roots;
        auto content = Asset::ReadContent(Utf8(directory.path()));
        REQUIRE(content.has_value());
        auto manifest = Asset::WriteContentManifest(content->manifest, Asset::CatalogLayout::Lines);
        REQUIRE(manifest.has_value());
        CHECK(*manifest == Lf(ReadText(directory.path() / "content.json")));
        for (std::size_t index = 0; index < content->catalogs.size(); ++index) {
            CAPTURE(content->manifest.catalogs[index]);
            auto catalog = Asset::WriteCatalog(content->catalogs[index], Asset::CatalogLayout::Lines);
            REQUIRE(catalog.has_value());
            CHECK(*catalog == Lf(ReadText(directory.path() / content->manifest.catalogs[index])));
        }
    }
    MESSAGE(roots << " content roots in the repository");
}
