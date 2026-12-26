// Opening a game by its folder, from its content files alone.
#include "editor/foundation/Project.hpp"

#include "TestSupport.hpp"

using namespace editor;
using namespace editor_tests;
namespace fs = std::filesystem;

TEST_CASE("a game opens from its content files: maps, lists, the player's size") {
    const auto root = MakeProject("project-open");
    const Project project = Need(OpenProject(ProjectFolder(root)));
    CHECK(project.problems.empty());
    CHECK(project.PathOf("scenes/town.json") == Utf8(ContentFolder(root) / "scenes/town.json"));
    REQUIRE(project.maps.size() == 2);
    CHECK(project.maps[0].id == "town");
    CHECK(project.maps[0].scene == "scenes/town.json");
    CHECK_FALSE(project.maps[1].scene.has_value());
    CHECK(project.lists.at("loot_tables") == std::vector<std::string>{"crate", "rare"});
    CHECK(project.lists.at("timelines") == std::vector<std::string>{"sample.leave"});
    REQUIRE(project.player.has_value());
    CHECK(project.player->radius == 0.35);
}

TEST_CASE("what cannot be read is said, and the rest of the game opens") {
    const auto root = MakeProject("project-broken");
    const auto content = ContentFolder(root);
    WriteFile(content / "loot/crate.json", "{");
    WriteFile(content / "maps/bare.json", R"({"id": "bare", "map": "sample.map.bare", "scene": 5})");
    WriteFile(content / "asset_catalog.json", "{");
    fs::remove(content / "characters/player/character.json");
    const Project project = Need(OpenProject(ProjectFolder(root)));
    CHECK(project.maps.size() == 1);
    // Not an empty list: nothing is said about references to it.
    CHECK_FALSE(project.lists.contains("loot_tables"));
    CHECK(project.lists.contains("merchants"));
    CHECK_FALSE(project.player.has_value());
    CHECK_FALSE(project.lists.contains("timelines"));
    std::vector<std::string> said;
    for (const Problem& problem : project.problems) {
        said.push_back(std::get<Phrase>(problem.message).word);
        CHECK(Words::Foundation().Has(said.back()));
    }
    CHECK(said == std::vector<std::string>{"project.map", "project.catalog", "project.list", "project.player"});

    const auto none = OpenProject(Utf8(root));
    REQUIRE_FALSE(none.has_value());
    CHECK(none.error().code == ErrorCode::NotAProject);
}
