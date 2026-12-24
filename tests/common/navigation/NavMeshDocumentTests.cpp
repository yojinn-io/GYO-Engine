#include "doctest/doctest.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "NavTexts.hpp"
#include "engine/asset/AssetSnapshot.hpp"
#include "engine/asset/AssetStore.hpp"
#include "engine/navigation/NavMesh.hpp"
#include "engine/navigation/NavMeshDocument.hpp"
#include "engine/navigation/NavMeshLoaders.hpp"

// The baked surface's Data Contract (navigation.zh-Hant.md): one case per rule of the index (N1 to N7) and of a tile
// (T1 to T7), each with the rule and the path of the offending value; the tile an index names; the loaders through the
// asset store.

using namespace GYO::Engine;
using namespace GYO::Engine::Navigation;
using namespace navigation_test;

namespace {

// "<rule> <path>" of the refusal, or "accepted".
template <class Parse>
std::string Refusal(const Parse& parse, const std::string& text, const NavigationErrorCode code) {
    const auto read = parse(text);
    if (read) return "accepted";
    CHECK(read.error().code == code);
    return read.error().message.substr(0, 2) + " " + read.error().detail;
}
std::string IndexRefusal(const std::string& text) { return Refusal(ParseNavMesh, text, NavigationErrorCode::InvalidNavMesh); }
std::string TileRefusal(const std::string& text) { return Refusal(ParseNavTile, text, NavigationErrorCode::InvalidNavTile); }

template <class Texts>
std::string With(std::string Texts::* const field, const std::string& value) {
    Texts texts;
    texts.*field = value;
    return texts.Text();
}
std::string Index(std::string IndexText::* const field, const std::string& value) { return IndexRefusal(With(field, value)); }
std::string Tile(std::string TileText::* const field, const std::string& value) { return TileRefusal(With(field, value)); }

} // namespace

TEST_CASE("index: a valid text reads as what it says") {
    const auto mesh = ParseNavMesh(IndexText{}.Text());
    REQUIRE(mesh.has_value());
    CHECK(*mesh == NavMeshDocument{kHexA, kHexB, "some tool 1", {"human", 0.25F, 1.8F, 0.5F}, 0.5F, 0.25F,
                                   {{{0, -1}, "tiles/t_0_-1.json", Sha(TileText{}.Text()), "some way"}}});
}

TEST_CASE("index rule N1: JSON with exactly the fields") {
    CHECK(IndexRefusal("{") == "N1 ");
    CHECK(IndexRefusal("[]") == "N1 ");
    CHECK(IndexRefusal("{\"schema\": \"gyo.nav_mesh\"}") == "N1 ");
    CHECK(IndexRefusal("{\"schema\": \"gyo.nav_mesh\", \"version\": 2}") == "N1 ");
    CHECK(Index(&IndexText::extra, ", \"more\": 1") == "N1 ");
}

TEST_CASE("index rule N2: the schema, and a version that says what to do") {
    CHECK(Index(&IndexText::schema, "\"gyo.nav_tile\"") == "N2 schema");
    CHECK(Index(&IndexText::schema, "1") == "N2 schema");
    CHECK(Index(&IndexText::version, "\"1\"") == "N2 version");
    CHECK(Index(&IndexText::version, "1") == "N2 version");
    // Another version has other fields; its message is still the version's.
    const auto newer = ParseNavMesh("{\"schema\": \"gyo.nav_mesh\", \"version\": 3, \"other\": 1}");
    REQUIRE_FALSE(newer.has_value());
    CHECK(newer.error().message == "N2: version 3 where this reads 2; bake it again");
}

TEST_CASE("index rule N3: the hashes and the tool's version") {
    CHECK(Index(&IndexText::map, "\"" + std::string(63, 'a') + "\"") == "N3 map_sha256");
    CHECK(Index(&IndexText::map, "\"" + std::string(64, 'A') + "\"") == "N3 map_sha256");
    CHECK(Index(&IndexText::settings, "1") == "N3 settings_sha256");
    CHECK(Index(&IndexText::build, "\"~" + std::string(63, 'a') + "\"") == "accepted");
    CHECK(Index(&IndexText::build, "\"\"") == "N3 build_version");
    CHECK(Index(&IndexText::build, "\"" + std::string(65, 'a') + "\"") == "N3 build_version");
    CHECK(Index(&IndexText::build, "\"a\\nb\"") == "N3 build_version");
}

TEST_CASE("index rule N4: the body") {
    const auto body = [](const std::string& name, const std::string& radius, const std::string& height, const std::string& step) {
        return Index(&IndexText::body, "{\"name\": " + name + ", \"radius\": " + radius + ", \"height\": " + height +
                                           ", \"max_step\": " + step + "}");
    };
    CHECK(body("\"az_19\"", "0.5", "1", "0") == "accepted");
    CHECK(body("\"A\"", "0.5", "1", "0") == "N4 body.name");
    CHECK(body("\"../a\"", "0.5", "1", "0") == "N4 body.name");
    CHECK(body("\"\"", "0.5", "1", "0") == "N4 body.name");
    CHECK(body("\"a\"", "0", "1", "0") == "N4 body.radius");
    CHECK(body("\"a\"", "-1", "1", "0") == "N4 body.radius");
    CHECK(body("\"a\"", "1025", "1", "0") == "N4 body.radius");
    CHECK(body("\"a\"", "\"1\"", "1", "0") == "N4 body.radius");
    CHECK(body("\"a\"", "0.5", "1", "1") == "N4 body.height");
    CHECK(body("\"a\"", "0.5", "1", "-0.5") == "N4 body.max_step");
    CHECK(body("\"a\"", "0.5", "1", "\"0\"") == "N4 body.max_step");
    CHECK(Index(&IndexText::body, "{\"name\": \"a\"}") == "N4 body");
}

TEST_CASE("index rule N5: the units") {
    CHECK(Index(&IndexText::unit, R"({"horizontal": 0, "vertical": 1})") == "N5 unit.horizontal");
    CHECK(Index(&IndexText::unit, R"({"horizontal": 1, "vertical": 1025})") == "N5 unit.vertical");
    CHECK(Index(&IndexText::unit, R"({"horizontal": 1})") == "N5 unit");
}

TEST_CASE("index rule N6: one tile, in a file under the index's directory") {
    CHECK(Index(&IndexText::tiles, "{}") == "N6 tiles");
    CHECK(Index(&IndexText::tiles, "[]") == "N6 tiles");
    const std::string one = IndexText::Tiles("[0, 0]", "z" + std::string(127, 'a'), kHexA);
    CHECK(Index(&IndexText::tiles, one) == "accepted");
    CHECK(Index(&IndexText::tiles, IndexText::Tiles("[0, 0]", "z" + std::string(128, 'a'), kHexA)) == "N6 tiles[0].file");
    CHECK(Index(&IndexText::tiles, one.substr(0, one.size() - 1) + ", " + one.substr(1)) == "N6 tiles");
    CHECK(Index(&IndexText::tiles, IndexText::Tiles("[0]", "a", kHexA)) == "N6 tiles[0].at");
    CHECK(Index(&IndexText::tiles, IndexText::Tiles("[0, 0.5]", "a", kHexA)) == "N6 tiles[0].at[1]");
    CHECK(Index(&IndexText::tiles, IndexText::Tiles("[0, 0]", "a", "b")) == "N6 tiles[0].sha256");
    CHECK(Index(&IndexText::tiles, IndexText::Tiles("[0, 0]", "a", kHexA, "\"\"")) == "N6 tiles[0].method");
    CHECK(Index(&IndexText::tiles, IndexText::Tiles("[0, 0]", "a", kHexA, "1")) == "N6 tiles[0].method");
    for (const char* const file : {"", "/a", "a/", "a//b", ".", "..", "../a", "a/../b", "a/./b", "a\\\\b", "A", "a."}) {
        CAPTURE(file);
        CHECK(Index(&IndexText::tiles, IndexText::Tiles("[0, 0]", file, kHexA)) == "N6 tiles[0].file");
    }
}

TEST_CASE("rule N7: a text over the limit is refused before it is read") {
    const auto filled = [](std::string text, const std::size_t size) { return text.append(size - text.size(), ' '); };
    CHECK(IndexRefusal(filled(IndexText{}.Text(), kMaxNavMeshTextBytes)) == "accepted");
    CHECK(IndexRefusal(filled(IndexText{}.Text(), kMaxNavMeshTextBytes + 1)) == "N7 ");
    CHECK(TileRefusal(filled(TileText{}.Text(), kMaxNavTileTextBytes)) == "accepted");
    CHECK(TileRefusal(filled(TileText{}.Text(), kMaxNavTileTextBytes + 1)) == "N7 ");
}

TEST_CASE("tile: a valid text reads as what it says") {
    const auto tile = ParseNavTile(TileText{}.Text());
    REQUIRE(tile.has_value());
    CHECK(tile->at == NavTileKey{0, -1});
    CHECK(tile->vertices == std::vector<Math::Vec3i>{{0, 0, 0}, {1, 0, 0}, {2, 1, 0}, {2, 1, 1}, {1, 0, 1}, {0, 0, 1}, {1, 1, 0}, {1, 1, 1}});
    CHECK(tile->polygons == std::vector<NavPolygon>{{0, 1, 4, 5}, {1, 2, 3, 4}});
    CHECK(tile->floors == std::vector<NavPolygon>{{0, 1, 4, 5}, {6, 2, 3, 7}});
    CHECK(tile->polygonFloors == std::vector<std::vector<std::uint32_t>>{{0}, {1}});
    CHECK(tile->textSha256 == Sha(TileText{}.Text()));
}

TEST_CASE("tile rules T1 and T2: the fields, the schema and the version") {
    CHECK(TileRefusal("") == "T1 ");
    CHECK(TileRefusal("{\"version\": 2}") == "T1 ");
    CHECK(Tile(&TileText::extra, ", \"more\": 1") == "T1 ");
    CHECK(Tile(&TileText::schema, "\"gyo.nav_mesh\"") == "T2 schema");
    CHECK(Tile(&TileText::version, "1") == "T2 version");
    // A tile of the first version, which has no floors: its message is the version's.
    const auto older = ParseNavTile("{\"schema\": \"gyo.nav_tile\", \"version\": 1, \"at\": [0, 0], \"vertices\": [], \"polygons\": []}");
    REQUIRE_FALSE(older.has_value());
    CHECK(older.error().message == "T2: version 1 where this reads 2; bake it again");
}

TEST_CASE("tile rule T3: whole coordinates within 2^20") {
    CHECK(Tile(&TileText::at, "[1048577, 0]") == "T3 at[0]");
    CHECK(Tile(&TileText::vertices, "0") == "T3 vertices");
    const auto last = [](const std::string& vertex) {
        return Tile(&TileText::vertices, "[[0,0,0], [1,0,0], [2,1,0], [2,1,1], [1,0,1], " + vertex + ", [1,1,0], [1,1,1]]");
    };
    CHECK(last("[0,-1048576,1]") == "accepted");
    CHECK(last("[0,-1048577,1]") == "T3 vertices[5][1]");
    CHECK(last("[0,0,1.0]") == "T3 vertices[5][2]");
    CHECK(last("[0,0]") == "T3 vertices[5]");
}

TEST_CASE("tile rule T4: polygons and floors of 3 to 16 different vertices") {
    CHECK(Tile(&TileText::polygons, "[]") == "T4 polygons");
    CHECK(Tile(&TileText::polygons, "[[0,1]]") == "T4 polygons[0]");
    CHECK(Tile(&TileText::polygons, "[[0,1,8]]") == "T4 polygons[0][2]");
    CHECK(Tile(&TileText::polygons, "[[0,-1,4]]") == "T4 polygons[0][1]");
    CHECK(Tile(&TileText::polygons, "[[0,1,4,1]]") == "T4 polygons[0][3]");
    CHECK(Tile(&TileText::polygons, "[[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16]]") == "T4 polygons[0]");
    CHECK(Tile(&TileText::floors, "[]") == "T4 floors");
    CHECK(Tile(&TileText::floors, "[[0,1,4,5], [6,2,8]]") == "T4 floors[1][2]");
}

TEST_CASE("tile rule T5: convex, counter-clockwise, with an area") {
    // Corners on a straight side are allowed: the bottom goes through (1, 0).
    CHECK(Tile(&TileText::floors, "[[0,1,2,3,5], [6,2,3,7]]") == "accepted");
    TileText whole;
    whole.polygons = "[[0,1,2,3,5]]";
    whole.polygonFloors = "[[0, 1]]";
    CHECK(TileRefusal(whole.Text()) == "accepted");
    CHECK(Tile(&TileText::polygons, "[[0,1,2]]") == "T5 polygons[0]");
    CHECK(Tile(&TileText::polygons, "[[0,1,4,5], [4,3,2,1]]") == "T5 polygons[1]");
    CHECK(Tile(&TileText::floors, "[[0,1,4,5], [7,3,2,6]]") == "T5 floors[1]");
    TileText tile;
    tile.vertices = "[[0,0,0], [4,0,0], [4,0,4], [2,0,1], [0,0,4]]";
    tile.polygons = "[[0,1,2,3,4]]";
    CHECK(TileRefusal(tile.Text()) == "T5 polygons[0]");
    // A five-pointed star turns left at every corner and is not convex.
    tile.vertices = "[[0,0,10], [-6,0,-8], [10,0,3], [-10,0,3], [6,0,-8]]";
    CHECK(TileRefusal(tile.Text()) == "T5 polygons[0]");
}

TEST_CASE("tile rule T6: a side has one polygon in each direction") {
    CHECK(Tile(&TileText::polygons, "[[0,1,4,5], [1,2,3,4], [0,1,2,3]]") == "T6 polygons[2][0]");
}

TEST_CASE("tile rule T7: every polygon lists the floors under it, from the lowest, each once") {
    const auto lists = [](const std::string& text) { return Tile(&TileText::polygonFloors, text); };
    CHECK(lists("[[0], [0, 1]]") == "accepted");
    CHECK(lists("{}") == "T7 polygon_floors");
    CHECK(lists("[[0]]") == "T7 polygon_floors");
    CHECK(lists("[[0], [1], [1]]") == "T7 polygon_floors");
    CHECK(lists("[[0], 1]") == "T7 polygon_floors[1]");
    CHECK(lists("[[0], []]") == "T7 polygon_floors[1]");
    CHECK(lists("[[0], [2]]") == "T7 polygon_floors[1][0]");
    CHECK(lists("[[-1], [1]]") == "T7 polygon_floors[0][0]");
    CHECK(lists("[[0], [1, 0]]") == "T7 polygon_floors[1][1]");
    CHECK(lists("[[0], [1, 1]]") == "T7 polygon_floors[1][1]");
}

TEST_CASE("Build: the tile is the one the index names") {
    const auto build = [](const IndexText& indexText, const TileText& tileText) {
        const auto index = ParseNavMesh(indexText.Text());
        const auto tile = ParseNavTile(tileText.Text());
        REQUIRE(index.has_value());
        REQUIRE(tile.has_value());
        const NavTileDocument* const tiles[] = {&*tile};
        return NavMesh::Build(*index, tiles);
    };
    const auto mesh = build({}, {});
    REQUIRE(mesh.has_value());
    CHECK(mesh->Body() == NavBody{"human", 0.25F, 1.8F, 0.5F});
    CHECK(mesh->MapSha256() == kHexA);
    REQUIRE(mesh->PolygonCount() == 2);
    // The shared side makes them neighbours; the units make vertex 2 (2, 1, 0) the world's (1, 0.25, 0).
    CHECK(mesh->Edges(0)[1].neighbour == 1);
    CHECK(mesh->Edges(1)[3].neighbour == 0);
    CHECK(mesh->Edges(0)[0].neighbour == NavMesh::kNoPolygon);
    const Math::Vec3d corner = mesh->Vertex(mesh->Edges(1)[1].vertex);
    CHECK(corner.x == 1.0);
    CHECK(corner.y == 0.25);
    CHECK(corner.z == 0.0);
    REQUIRE(mesh->FloorsUnder(1).size() == 1);
    const auto floor = mesh->Floor(mesh->FloorsUnder(1)[0]);
    REQUIRE(floor.size() == 4);
    CHECK(mesh->Vertex(floor[0]).y == 0.25);
    // Vertex 1 is at height 0 and both floors touch it: the one at 0 is nearer.
    CHECK(mesh->OnFloor(mesh->Edges(1)[0].vertex).y == 0.0);

    TileText changed;
    changed.vertices = "[[0,0,0], [1,0,0], [2,2,0], [2,2,1], [1,0,1], [0,0,1], [1,1,0], [1,1,1]]";
    const auto other = build({}, changed);
    REQUIRE_FALSE(other.has_value());
    CHECK(other.error().code == NavigationErrorCode::InvalidNavTile);
    CHECK(other.error().detail == "tiles/t_0_-1.json");
    IndexText elsewhere;
    elsewhere.tiles = IndexText::Tiles("[1, -1]", "a", Sha(TileText{}.Text()));
    CHECK_FALSE(build(elsewhere, {}).has_value());
}

namespace {

// Runs each job where it is submitted.
class InlineExecutor final : public Asset::AssetExecutor {
public:
    void Submit(Job job) override {
        queue_.push_back(std::move(job));
        if (running_) return;
        running_ = true;
        while (!queue_.empty()) {
            Job next = std::move(queue_.front());
            queue_.pop_front();
            next();
        }
        running_ = false;
    }

private:
    std::deque<Job> queue_;
    bool running_ = false;
};

struct Content final {
    std::filesystem::path root =
        std::filesystem::temp_directory_path() / ("gyo_navigation_" + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
    Content() { std::filesystem::create_directories(root / "nav" / "tiles"); }
    Content(const Content&) = delete;
    Content& operator=(const Content&) = delete;
    ~Content() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    void Write(const std::string& path, const std::string& text) const {
        std::ofstream(root / path, std::ios::binary).write(text.data(), static_cast<std::streamsize>(text.size()));
    }
};

Asset::CatalogEntry Entry(const std::string& id, const std::string& type, const std::string& path,
                          std::optional<std::string> settings = std::nullopt) {
    Asset::CatalogEntry entry;
    entry.id = Asset::AssetId(id);
    entry.type = type;
    entry.path = path;
    entry.settings = std::move(settings);
    return entry;
}

} // namespace

TEST_CASE("loaders: the index references its tile, both read as Parse does, and a bad text or settings fail") {
    const Content content;
    content.Write("nav/nav.json", IndexText{}.Text());
    content.Write("nav/tiles/t_0_-1.json", TileText{}.Text());
    content.Write("nav/bad.json", "{}");
    InlineExecutor executor;
    Asset::AssetStoreOptions options;
    options.contentRoot = content.root.string();
    const std::vector<Asset::CatalogEntry> entries{
        Entry("game.nav", "nav_mesh", "nav/nav.json"),
        Entry("game.nav.tile", "nav_tile", "nav/tiles/t_0_-1.json"),
        Entry("game.bad_mesh", "nav_mesh", "nav/bad.json"),
        Entry("game.bad_tile", "nav_tile", "nav/bad.json"),
        Entry("game.settings", "nav_mesh", "nav/nav.json", R"({"x":1})"),
    };
    Asset::AssetStore store(entries, options, &executor);
    REQUIRE(store.Loaders().Register<NavMeshLoader>().has_value());
    REQUIRE(store.Loaders().Register<NavTileLoader>().has_value());

    const auto index = store.Read(store.Request<NavMeshAsset>(Asset::AssetId("game.nav")));
    REQUIRE(index != nullptr);
    CHECK(index->document == *ParseNavMesh(IndexText{}.Text()));
    REQUIRE(index->tiles.size() == 1);
    CHECK(index->tiles[0].Id() == Asset::AssetId("game.nav.tile"));
    const auto tile = store.Read(store.Request(index->tiles[0]));
    REQUIRE(tile != nullptr);
    const NavTileDocument* const tiles[] = {tile.get()};
    CHECK(NavMesh::Build(index->document, tiles).has_value());

    CHECK(store.Read(store.Request<NavMeshAsset>(Asset::AssetId("game.bad_mesh"))) == nullptr);
    CHECK(store.Read(store.Request<NavTileDocument>(Asset::AssetId("game.bad_tile"))) == nullptr);
    CHECK(store.Read(store.Request<NavMeshAsset>(Asset::AssetId("game.settings"))) == nullptr);
    CHECK(NavTileLoader{}.ParseSettings(std::string_view("{}")).has_value());
    CHECK_FALSE(NavTileLoader{}.ParseSettings(std::string_view(R"({"x":1})")).has_value());
}
