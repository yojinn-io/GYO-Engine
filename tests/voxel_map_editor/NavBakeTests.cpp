// The navigation bake (tools/voxel_map_editor/include/voxel_map_editor/NavBake.hpp; navigation.zh-Hant.md, "The tool"):
// the author's files rule by rule, the surface against the boxes it was baked from, a body moved along its paths, and
// data that is out of date.
#include "NavFloors.hpp"
#include "NavSeams.hpp"
#include "NavSurvey.hpp"
#include "NavTiles.hpp"
#include "SurfaceRefusal.hpp"
#include "TestSupport.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace voxel_map_editor;
using namespace voxel_map_editor::test;

namespace {

namespace Json = GYO::Engine::Json;
using Math::Aabbd;

std::string SettingsRefusal(const std::string& text) {
    const auto read = ParseNavSettings(text);
    if (read) return "accepted";
    CHECK(read.error().code == ErrorCode::InvalidNavSettings);
    return read.error().detail;
}
std::string BodiesRefusal(const std::string& text) {
    const auto read = ParseNavBodies(text);
    if (read) return "accepted";
    CHECK(read.error().code == ErrorCode::InvalidNavSettings);
    return read.error().detail;
}

const std::string kSettings =
    R"({"version": 2, "bodies": ["human"], "voxel": {"size": 0.125, "height": 0.0625}, "solids": [{"poses": [{"at": [0, 0, 0], "yaw": 0}], "boxes": [{"min": [0, -1, 0], "max": [8, 0, 8]}]}]})";
const std::string kBodies = R"({"version": 1, "bodies": [{"name": "human", "radius": 0.25, "height": 1.8, "max_step": 0.5}]})";

std::string Replaced(std::string text, const std::string& what, const std::string& with) {
    const auto at = text.find(what);
    REQUIRE(at != std::string::npos);
    return text.replace(at, what.size(), with);
}

void Write(const std::filesystem::path& path, const std::string& text) {
    std::ofstream(path, std::ios::binary).write(text.data(), static_cast<std::streamsize>(text.size()));
}

Aabbd Ground(const double side) { return {{0, -1, 0}, {side, 0, side}}; }

// A post in the open: going round it takes the body past four outer corners.
std::vector<Aabbd> Post() { return {Ground(6), {{2.5, 0, 2.5}, {3.5, 2, 3.5}}}; }

// Two steps that meet diagonally: seen from the lowest quarter, the highest is a corner away and nothing between them is
// more than one step.
std::vector<Aabbd> DiagonalSteps() {
    return {Ground(6), {{3, 0, 0}, {6, 0.5, 3}}, {{0, 0, 3}, {3, 0.5, 6}}, {{3, 0, 3}, {6, 1, 6}}};
}

// The same with the highest one voxel more than a step up from the lowest: only seen across the corner.
std::vector<Aabbd> DiagonalLedge() {
    return {Ground(6), {{3, 0, 0}, {6, 0.25, 3}}, {{0, 0, 3}, {3, 0.25, 6}}, {{3, 0, 3}, {6, 0.5625, 6}}};
}

// A ceiling with room for the body under it and beside it, but one voxel too low for who stands on the quarter across
// the corner, 0.5 higher.
std::vector<Aabbd> DiagonalCeiling() {
    return {Ground(6), {{3, 0, 0}, {6, 0.25, 3}}, {{0, 0, 3}, {3, 0.25, 6}}, {{3, 0, 3}, {6, 0.5, 6}}, {{0, 2.25, 0}, {3, 2.75, 3}}};
}

// The hanging box is too low over one cell of the block only, and the cells round that one are walkable.
std::vector<Aabbd> LoneCell() { return {Ground(2.5), {{1, 0, 1}, {1.5, 0.5, 1.5}}, {{1.625, 2.0625, 1.625}, {2.125, 2.5, 2.125}}}; }

// A step, a ledge too high to take, a lintel too low to pass and one high enough, and a wall.
std::vector<Aabbd> Mixed() {
    return {Ground(8),
            {{5, 0, 0}, {8, 0.5, 3}},
            {{6, 0, 5}, {8, 1.25, 8}},
            {{1, 1.5, 5}, {2.5, 2, 6}},
            {{3, 1.875, 5}, {4.5, 2.5, 6}},
            {{1, 0, 1}, {2, 3, 2}}};
}

void CheckSurface(const BakedSurface& surface) {
    const Agreement agreement = CompareWithSolids(surface);
    CHECK(agreement.walkable > 0);
    CHECK(agreement.walkable == agreement.area);
    CHECK(agreement.unsafe == 0);
    CHECK(agreement.unexplained == 0);
}

struct Walked final {
    int reached = 0;
    // Reached, or not, against what the cells are.
    int wrong = 0;
    // At worst.
    Followed followed;
};

Walked Walk(const BakedSurface& surface, const int pairs) {
    const Physics::BoxSet solids = BoxesOf(surface.source);
    SurfacePoints points(surface, 11);
    Nav::PathSearch search;
    Walked walked;
    for (int i = 0; i < pairs; ++i) {
        const Math::Vec3 start = points.Next();
        const Math::Vec3 goal = points.Next();
        CAPTURE(i);
        const auto path = Nav::FindPath(surface.mesh, search, start, goal, {0.0F, surface.source.body.maxStep});
        REQUIRE(path.has_value());
        const bool reached = path->end == Nav::PathEnd::Goal;
        if (reached) ++walked.reached;
        if (reached != surface.cells.Joined(start, goal)) ++walked.wrong;
        const Followed followed = Follow(surface, solids, *path);
        walked.followed.deepest = std::max(walked.followed.deepest, followed.deepest);
        walked.followed.offFloor = std::max(walked.followed.offFloor, followed.offFloor);
        walked.followed.offFeet = std::max(walked.followed.offFeet, followed.offFeet);
    }
    return walked;
}

// Float rounding only: standing exactly a radius away counts as touching with 0.
constexpr double kTouching = 1e-3;

void CheckPaths(const BakedSurface& surface, const int pairs) {
    const Walked walked = Walk(surface, pairs);
    CHECK(walked.reached > pairs / 2);
    CHECK(walked.wrong == 0);
    CHECK(walked.followed.deepest < kTouching);
    CHECK(walked.followed.offFloor < kSameHeight);
    CHECK(walked.followed.offFeet < surface.source.body.maxStep + kSameHeight);
}

// The same solids in tiles of this side in metres, from the origin on, so many each way.
NavSource Split(NavSource source, const double side, const int across) {
    source.tiling.tiles.clear();
    for (int x = 0; x < across; ++x) {
        for (int z = 0; z < across; ++z) source.tiling.tiles.push_back({x, z});
    }
    source.tiling.side = side;
    return source;
}

// Every two cells beside each other at a line between tiles, both ways: a path goes straight over from middle to middle
// exactly where the boxes let a body.
void CheckLines(const BakedSurface& surface) {
    const NavTiling& tiling = surface.source.tiling;
    const double size = surface.cells.Size();
    const auto atLine = [&](const int cell, const double origin) { return std::abs(std::remainder(cell * size - origin, tiling.side)) < 1e-6; };
    Nav::PathSearch search;
    int over = 0;
    int wrong = 0;
    for (const SurfaceCells::Cell& cell : surface.cells.All()) {
        for (const std::size_t way : {std::size_t{0}, std::size_t{1}}) {
            const int x = cell.x + (way == 0 ? 1 : 0);
            const int z = cell.z + (way == 0 ? 0 : 1);
            if (!(way == 0 ? atLine(x, tiling.originX) : atLine(z, tiling.originZ))) continue;
            for (const int other : surface.cells.At(x, z)) {
                const bool joined = cell.beside[way] == other;
                const Math::Vec3 here = surface.cells.PointOf(cell);
                const Math::Vec3 there = surface.cells.PointOf(surface.cells.All()[static_cast<std::size_t>(other)]);
                for (const auto& [from, to] : {std::pair{here, there}, std::pair{there, here}}) {
                    const auto path = Nav::FindPath(surface.mesh, search, from, to, {0.0F, kSameHeight});
                    REQUIRE(path.has_value());
                    const bool straight = path->end == Nav::PathEnd::Goal && LengthOf(*path) < 1.01 * size;
                    if (straight != joined) ++wrong;
                }
                if (joined) ++over;
            }
        }
    }
    CHECK(over > 0);
    CHECK(wrong == 0);
}

std::vector<std::tuple<int, int, double>> PlacesOf(const BakedSurface& surface) {
    std::vector<std::tuple<int, int, double>> places;
    for (const SurfaceCells::Cell& cell : surface.cells.All()) places.push_back({cell.x, cell.z, cell.floor});
    return places;
}

// The surface in tiles against the same in one: no cell more or less, as many ways, and none much longer.
void CheckSplit(const NavSource& source, const double side, const int across) {
    const BakedSurface whole = BakeSurface(source);
    const BakedSurface split = BakeSurface(Split(source, side, across));
    CHECK(split.tiles.size() > 1);
    CHECK(PlacesOf(split) == PlacesOf(whole));
    CheckSurface(split);
    CheckLines(split);
    CheckPaths(split, 1000);

    SurfacePoints points(whole, 23);
    Nav::PathSearch search;
    int compared = 0;
    int longer = 0;
    for (int i = 0; i < 400; ++i) {
        const Math::Vec3 start = points.Next();
        const Math::Vec3 goal = points.Next();
        const auto one = Nav::FindPath(whole.mesh, search, start, goal, {0.0F, kSameHeight});
        const auto other = Nav::FindPath(split.mesh, search, start, goal, {0.0F, kSameHeight});
        REQUIRE(one.has_value());
        REQUIRE(other.has_value());
        CHECK(one->end == other->end);
        if (one->end != Nav::PathEnd::Goal) continue;
        ++compared;
        if (LengthOf(*other) > 1.1 * LengthOf(*one) + 1e-6) ++longer;
    }
    REQUIRE(compared > 0);
    // The declaration's limit (navigation-2-declaration.zh-Hant.md, section 6).
    CHECK(longer <= 0.05 * compared);
}

} // namespace

TEST_CASE("nav settings: a valid text reads as what it says, and each rule refuses with the path") {
    const auto settings = ParseNavSettings(kSettings);
    REQUIRE(settings.has_value());
    CHECK(settings->bodies == std::vector<std::string>{"human"});
    CHECK(settings->voxel.size == 0.125);
    CHECK(settings->voxel.height == 0.0625);
    REQUIRE(settings->solids.size() == 1);
    CHECK(settings->solids[0].minimum.y == -1.0);
    CHECK(settings->solids[0].maximum.z == 8.0);

    CHECK(SettingsRefusal("{") == "");
    CHECK(SettingsRefusal(Replaced(kSettings, "\"solids\"", "\"walls\"")) == "");
    CHECK(SettingsRefusal(Replaced(kSettings, "\"version\": 2", "\"version\": 1")) == "version");
    CHECK(SettingsRefusal(Replaced(kSettings, "[\"human\"]", "[]")) == "bodies");
    CHECK(SettingsRefusal(Replaced(kSettings, "[\"human\"]", "\"human\"")) == "bodies");
    CHECK(SettingsRefusal(Replaced(kSettings, "[\"human\"]", "[\"a\", \"b\", \"a\"]")) == "bodies[2]");
    CHECK(ParseNavSettings(Replaced(kSettings, "[\"human\"]", "[\"b\", \"a\"]"))->bodies == std::vector<std::string>{"b", "a"});
    CHECK(SettingsRefusal(Replaced(kSettings, "\"human\"", "\"A B\"")) == "bodies[0]");
    CHECK(SettingsRefusal(Replaced(kSettings, "0.125", "0")) == "voxel.size");
    CHECK(SettingsRefusal(Replaced(kSettings, "0.0625", "-1")) == "voxel.height");
    CHECK(SettingsRefusal(Replaced(kSettings, "[0, -1, 0]", "[0, -1]")) == "solids[0].boxes[0].min");
    CHECK(SettingsRefusal(Replaced(kSettings, "[0, -1, 0]", "[0, \"a\", 0]")) == "solids[0].boxes[0].min[1]");
    CHECK(SettingsRefusal(Replaced(kSettings, "[0, -1, 0]", "[0, 0, 0]")) == "solids[0].boxes[0]");
    CHECK(SettingsRefusal(Replaced(kSettings, "[0, -1, 0]", "[8, -1, 0]")) == "solids[0].boxes[0]");
    CHECK(SettingsRefusal(Replaced(kSettings, "[8, 0, 8]", "[65536, 0, 8]")) == "accepted");
    CHECK(SettingsRefusal(Replaced(kSettings, "\"yaw\": 0", "\"yaw\": \"0\"")) == "solids[0].poses[0].yaw");
    CHECK(SettingsRefusal(Replaced(kSettings, "[{\"at\": [0, 0, 0], \"yaw\": 0}]", "[]")) == "solids[0].poses");
    CHECK(SettingsRefusal(Replaced(kSettings, "\"poses\"", "\"object\": 1, \"poses\"")) == "accepted");
    CHECK(SettingsRefusal(Replaced(kSettings, "\"poses\"", "\"kind\": 1, \"poses\"")) == "solids[0]");
}

TEST_CASE("nav settings: a solid is its boxes, or a shape's, at each of its poses, turned and out to whole voxels") {
    const std::string boxes = R"("boxes": [{"min": [0, -1, 0], "max": [8, 0, 8]}])";
    const std::string named = Replaced(kSettings, boxes, R"("shape": "roof.a")");
    const auto with = [&](const std::string& shapes) { return Replaced(named, "\"solids\"", "\"shapes\": " + shapes + ", \"solids\""); };
    CHECK_MESSAGE(SettingsRefusal(named) == "solids[0].shape", "[nr-shape] no shapes");
    CHECK_MESSAGE(SettingsRefusal(with(R"({"roof.b": [{"min": [0, 0, 0], "max": [1, 1, 1]}]})")) == "solids[0].shape", "[nr-shape] another");
    CHECK_MESSAGE(SettingsRefusal(with(R"({"roof.a": []})")) == "shapes.roof.a", "[nr-shape] of no box");
    CHECK_MESSAGE(SettingsRefusal(Replaced(kSettings, boxes, boxes + R"(, "shape": "roof.a")")) == "solids[0]", "[nr-shape] both");
    CHECK_MESSAGE(SettingsRefusal(Replaced(kSettings, ", " + boxes, "")) == "solids[0]", "[nr-shape] neither");

    // A quarter turn takes +Z to +X. Its rounding, and 0.8 mm, are no voxel more; 1.2 mm are one. A sheet is one voxel thick.
    const std::string shapes = R"({"roof.a": [{"min": [0, 0, 0], "max": [0.5, 1.0008, 1]}, {"min": [0, 0, 0], "max": [0.5, 1.0012, 1]}, {"min": [0, 0.4999, 0], "max": [1, 0.5001, 1]}]})";
    const auto read = ParseNavSettings(Replaced(with(shapes), R"({"at": [0, 0, 0], "yaw": 0})", R"({"at": [2, 1, 4], "yaw": 1.5707963}, {"at": [2, 1, 4], "yaw": 0})"));
    REQUIRE(read.has_value());
    const auto is = [&](const std::size_t solid, const Aabbd& box) {
        const Aabbd& got = read->solids.at(solid);
        return got.minimum.x == box.minimum.x && got.minimum.y == box.minimum.y && got.minimum.z == box.minimum.z && got.maximum.x == box.maximum.x &&
               got.maximum.y == box.maximum.y && got.maximum.z == box.maximum.z;
    };
    REQUIRE(read->solids.size() == 6);
    CHECK_MESSAGE(is(0, {{2, 1, 3.5}, {3, 2, 4}}), "[nr-align] a quarter turn");
    CHECK_MESSAGE(is(1, {{2, 1, 3.5}, {3, 2.0625, 4}}), "[nr-align] more than the rounding");
    CHECK_MESSAGE(is(2, {{2, 1.5, 3}, {3, 1.5625, 4}}), "[nr-align] a sheet");
    CHECK_MESSAGE(is(3, {{2, 1, 4}, {2.5, 2, 5}}), "[nr-align] its other pose");
}

TEST_CASE("nav bodies: a valid text reads as what it says, and each rule refuses with the path") {
    const auto bodies = ParseNavBodies(kBodies);
    REQUIRE(bodies.has_value());
    CHECK(*bodies == std::vector<Nav::NavBody>{{"human", 0.25F, 1.8F, 0.5F}});

    CHECK(BodiesRefusal(Replaced(kBodies, "\"version\": 1", "\"version\": 2")) == "version");
    CHECK(BodiesRefusal(Replaced(kBodies, "\"radius\"", "\"size\"")) == "bodies[0]");
    CHECK(BodiesRefusal(Replaced(kBodies, "0.25", "0")) == "bodies[0].radius");
    CHECK(BodiesRefusal(Replaced(kBodies, "1.8", "\"1.8\"")) == "bodies[0].height");
    CHECK(BodiesRefusal(Replaced(kBodies, "0.5}", "0}")) == "accepted");
    CHECK(BodiesRefusal(Replaced(kBodies, "0.5}", "1.8}")) == "bodies[0].max_step");
    CHECK(BodiesRefusal(Replaced(kBodies, "0.5}", "-0.5}")) == "bodies[0].max_step");
    const std::string one = R"({"name": "human", "radius": 0.25, "height": 1.8, "max_step": 0.5})";
    CHECK(BodiesRefusal(Replaced(kBodies, one, one + ", " + one)) == "bodies[1].name");
}

TEST_CASE("nav bake: the surface is where a body fits, and only a solid or an edge near by takes any away") {
    SUBCASE("a post") { CheckSurface(BakeSurface(HumanSource(Post()))); }
    SUBCASE("two steps that meet diagonally") { CheckSurface(BakeSurface(HumanSource(DiagonalSteps()))); }
    SUBCASE("a ledge across a corner") { CheckSurface(BakeSurface(HumanSource(DiagonalLedge()))); }
    SUBCASE("a ceiling across a corner") { CheckSurface(BakeSurface(HumanSource(DiagonalCeiling()))); }
    SUBCASE("one cell among walkable ones") { CheckSurface(BakeSurface(HumanSource(LoneCell()))); }
    SUBCASE("steps, ledges, lintels and a wall") {
        const BakedSurface surface = BakeSurface(HumanSource(Mixed()));
        CheckSurface(surface);
        CHECK(OnSurface(surface.mesh, 6.5, 0.5, 1.5));
        CHECK_FALSE(OnSurface(surface.mesh, 1.75, 0, 5.5));
        CHECK(OnSurface(surface.mesh, 3.75, 0, 5.5));
    }
}

// What the bake promises: standing exactly on the surface's rim included.
TEST_CASE("nav bake: a body moved along any path touches nothing above one step") {
    SUBCASE("a post") { CheckPaths(BakeSurface(HumanSource(Post())), 1000); }
    SUBCASE("two steps that meet diagonally") { CheckPaths(BakeSurface(HumanSource(DiagonalSteps())), 1000); }
    SUBCASE("a ledge across a corner") { CheckPaths(BakeSurface(HumanSource(DiagonalLedge())), 1000); }
    SUBCASE("a ceiling across a corner") { CheckPaths(BakeSurface(HumanSource(DiagonalCeiling())), 1000); }
    SUBCASE("one cell among walkable ones") { CheckPaths(BakeSurface(HumanSource(LoneCell())), 1000); }
    SUBCASE("steps, ledges, lintels and a wall") { CheckPaths(BakeSurface(HumanSource(Mixed())), 1000); }
}

// Floors at 0, 0.25 and 0.5 meet where the surface turns round a post: x = z = 3.75, a radius from it.
TEST_CASE("nav bake: a path turning where three floors meet is on the highest") {
    const BakedSurface surface = BakeSurface(HumanSource(
        {{{0, -1, 0}, {8, 0, 8}}, {{3.75, 0, 0}, {8, 0.25, 3.75}}, {{0, 0, 3.75}, {3.75, 0.5, 8}}, {{4, 0, 4}, {5, 3, 5}}}));
    CheckSurface(surface);
    std::vector<double> floors = SurfaceFloorsAt(surface, 3.75, 3.75);
    std::sort(floors.begin(), floors.end());
    CHECK(floors == std::vector<double>{0.0, 0.25, 0.5});
    Nav::PathSearch search;
    const auto path = Nav::FindPath(surface.mesh, search, {3.0625F, 0.5F, 4.9375F}, {4.9375F, 0.25F, 3.0625F}, {0.0F, kSameHeight});
    REQUIRE(path.has_value());
    REQUIRE(path->points.size() == 3);
    CHECK(Math::Length(path->points[1] - Math::Vec3{3.75F, 0.5F, 3.75F}) == 0.0F);
    CheckPaths(surface, 1000);
}

// The check above has to see the least the bake could get wrong: a surface made for a body one cell narrower.
TEST_CASE("nav bake: a surface one cell too large is found by moving the body") {
    for (const std::vector<Aabbd>& solids : {Post(), DiagonalSteps()}) {
        NavSource narrow = HumanSource(solids);
        const float radius = narrow.body.radius;
        narrow.body.radius = radius - static_cast<float>(narrow.voxel.size);
        BakedSurface surface = BakeSurface(narrow);
        surface.source.body.radius = radius;
        const double deepest = Walk(surface, 1000).followed.deepest;
        CAPTURE(solids.size());
        CHECK(deepest > kTouching);
        CHECK(std::isfinite(deepest));
    }
}

namespace {

namespace Recast = GYO::Plugins::Recast;

// Two regions, 4 x 2 cells and 4 x 1: the first is two polygons parted by a slanting side over floors at 0 and 1, the
// second lies over its left half, 40 up.
Recast::WalkableSurface TwoRegions() {
    Recast::WalkableSurface surface;
    surface.vertices = {{0, 0, 0}, {4, 1, 0}, {4, 1, 2}, {0, 0, 2}, {1, 0, 0}, {3, 1, 2}, {0, 40, 0}, {2, 40, 0}, {2, 40, 1}, {0, 40, 1}};
    surface.polygons = {{0, 4, 5, 3}, {4, 1, 2, 5}, {6, 7, 8, 9}};
    surface.regions = {1, 1, 2};
    for (int z = 0; z < 2; ++z) {
        for (int x = 0; x < 4; ++x) surface.cells.push_back({{x, x < 2 ? 0 : 1, z}, 1});
    }
    surface.cells.push_back({{0, 40, 0}, 2});
    surface.cells.push_back({{1, 40, 0}, 2});
    // A single cell, which has no polygon.
    surface.cells.push_back({{9, 0, 9}, 3});
    return surface;
}

std::string FloorsRefusal(const Recast::WalkableSurface& surface) {
    const auto tile = TileOf({0, 0}, surface);
    if (tile) return "accepted";
    CHECK(tile.error().code == ErrorCode::BuildRefused);
    return tile.error().detail;
}

} // namespace

TEST_CASE("nav floors: cells of one region and height are one floor, listed under every polygon over it") {
    const Recast::WalkableSurface surface = TwoRegions();
    const auto tile = TileOf({2, -1}, surface);
    REQUIRE(tile.has_value());
    CHECK(tile->at == Nav::NavTileKey{2, -1});
    CHECK(tile->polygons == surface.polygons);
    const auto corners = [&](const std::size_t floor) {
        std::vector<Math::Vec3i> at;
        for (const std::uint32_t vertex : tile->floors[floor]) at.push_back(tile->vertices[vertex]);
        return at;
    };
    REQUIRE(tile->floors.size() == 3);
    CHECK(corners(0) == std::vector<Math::Vec3i>{{0, 0, 0}, {2, 0, 0}, {2, 0, 2}, {0, 0, 2}});
    CHECK(corners(1) == std::vector<Math::Vec3i>{{2, 1, 0}, {4, 1, 0}, {4, 1, 2}, {2, 1, 2}});
    CHECK(corners(2) == std::vector<Math::Vec3i>{{0, 40, 0}, {2, 40, 0}, {2, 40, 1}, {0, 40, 1}});
    CHECK(tile->polygonFloors == std::vector<std::vector<std::uint32_t>>{{0, 1}, {0, 1}, {2}});
    // The ten there were, and the four corners that were not among them.
    CHECK(tile->vertices.size() == 14);
}

// The slanting side goes past the corner (100, 99) at a hundredth of a cell: the raised cell is under both triangles.
TEST_CASE("nav floors: a floor is listed however little of it a polygon is over") {
    Recast::WalkableSurface surface;
    surface.vertices = {{0, 0, 0}, {101, 0, 0}, {101, 0, 100}, {0, 0, 100}};
    surface.polygons = {{0, 1, 2}, {0, 2, 3}};
    surface.regions = {1, 1};
    for (int z = 0; z < 100; ++z) {
        for (int x = 0; x < 101; ++x) surface.cells.push_back({{x, x == 99 && z == 99 ? 1 : 0, z}, 1});
    }
    const auto tile = TileOf({0, 0}, surface);
    REQUIRE(tile.has_value());
    const auto raised = static_cast<std::uint32_t>(tile->floors.size() - 1);
    REQUIRE(tile->vertices[tile->floors[raised][0]] == Math::Vec3i{99, 1, 99});
    for (const std::vector<std::uint32_t>& floors : tile->polygonFloors) CHECK(floors.back() == raised);
}

TEST_CASE("nav floors: polygons and cells that are not the same are refused, with the one that is wrong") {
    CHECK(FloorsRefusal(TwoRegions()) == "accepted");
    Recast::WalkableSurface missing = TwoRegions();
    missing.cells.erase(missing.cells.begin() + 7);
    CHECK(FloorsRefusal(missing) == "polygons[1]");
    Recast::WalkableSurface more = TwoRegions();
    more.cells.push_back({{4, 1, 0}, 1});
    CHECK(FloorsRefusal(more).starts_with("floors["));
    Recast::WalkableSurface bare = TwoRegions();
    bare.cells.push_back({{10, 0, 9}, 3});
    CHECK(FloorsRefusal(bare) == "floors[3]");
    // Nor are two single floors a single cell.
    bare.cells.back().at.y = 1;
    CHECK(FloorsRefusal(bare) == "floors[3]");
}

TEST_CASE("nav bake: takes a step of max_step and no more") {
    const auto crossed = [](const double height, const float maxStep) {
        NavSource source = HumanSource({Ground(4), {{2, 0, 0}, {4, height, 4}}});
        source.body.maxStep = maxStep;
        const BakedSurface surface = BakeSurface(source);
        Nav::PathSearch search;
        const auto path = Nav::FindPath(surface.mesh, search, {1, 0, 2}, {3, static_cast<float>(height), 2}, {0.0F, 0.5F});
        REQUIRE(path.has_value());
        return path->end == Nav::PathEnd::Goal;
    };
    CHECK(crossed(0.5, 0.5F));
    CHECK_FALSE(crossed(0.5625, 0.5F));
    CHECK_FALSE(crossed(0.5, 0.25F));
}

TEST_CASE("nav bake: what cannot be baked is refused") {
    const auto refusal = [](const NavSource& source) {
        const auto baked = BakeNav(source);
        REQUIRE_FALSE(baked.has_value());
        CHECK(baked.error().code == ErrorCode::BuildRefused);
        return baked.error().message;
    };
    CHECK(refusal(HumanSource({})) == "there is nothing solid to stand on");
    CHECK(refusal(HumanSource({Ground(0.25)})) == "the body 'human' can stand nowhere");
    CHECK(refusal(HumanSource({Ground(513)})) ==
          "the solids span more cells than a tile holds (4096 sideways, 8190 up): larger voxels are needed");
    // Sideways it is either side, up it is the height.
    for (const Aabbd& solid : {Aabbd{{0, -1, 0}, {513, 0, 1}}, Aabbd{{0, -1, 0}, {1, 0, 513}}, Aabbd{{0, 0, 0}, {1, 512, 1}}}) {
        CHECK(refusal(HumanSource({solid})).starts_with("the solids span more cells"));
    }
    CHECK(BakeNav(HumanSource({{{0, -1, 0}, {512, 0, 1}}})).has_value());
    CHECK(refusal(HumanSource({Ground(131072)})).starts_with("the solids span more cells"));
    CHECK(refusal(HumanSource({Ground(200000)})) == "a solid is more than 2^20 cells from the origin");
    NavSource wide = HumanSource({Ground(100)});
    wide.body.radius = 20.0F;
    CHECK(refusal(wide).starts_with("Recast: "));
    NavSource unnamed = HumanSource({Ground(4)});
    unnamed.body.name = "..";
    CHECK(refusal(unnamed).starts_with("the navigation index: N4"));
}

TEST_CASE("nav bake: a floor Recast cannot cut is refused with its place in metres and what to do") {
    using GYO::Plugins::Recast::CellBox;
    using GYO::Plugins::Recast::RecastError;
    using GYO::Plugins::Recast::RecastErrorCode;
    const NavVoxel voxel{0.125, 0.0625};
    const Error placed =
        SurfaceRefusal(RecastError(RecastErrorCode::BuildFailed, "why", "polygons", CellBox{{12, 0, -17}, {24, 9, 32}}), voxel, {2, -1});
    CHECK(placed.code == ErrorCode::BuildRefused);
    CHECK(placed.message == "Recast could not cut the floor from (1.5, 0, -2.125) to (3, 0.5625, 4) into polygons: move a solid there by a "
                            "voxel, or choose another voxel size");
    CHECK(placed.detail == "tile (2, -1); why");
    const Error unplaced = SurfaceRefusal(RecastError(RecastErrorCode::BuildFailed, "out of memory", "outlines"), voxel, {2, -1});
    CHECK(unplaced.code == ErrorCode::BuildRefused);
    CHECK(unplaced.message == "Recast: out of memory");
}

// Recast's usual regions fill the lone cell. The surface is right either way (above); that it was cut the second way has to
// be said where the author looks: at the bake, in the file and at the check.
TEST_CASE("nav bake: a tile cut the second way says so, with why, where and what to do") {
    const NavSource usual = HumanSource(Post());
    const auto plain = BakeNav(usual);
    REQUIRE(plain.has_value());
    CHECK(plain->notes.empty());
    CHECK(Nav::ParseNavMesh(plain->index)->tiles.front().method == "watershed");

    const NavSource source = HumanSource(LoneCell());
    const auto baked = BakeNav(source);
    REQUIRE(baked.has_value());
    CHECK(Nav::ParseNavMesh(baked->index)->tiles.front().method == "monotone");
    REQUIRE(baked->notes.size() == 1);
    CHECK(baked->notes.front() ==
          "tile (0, 0) was cut the second way (monotone), so paths over it may be longer: the usual one (watershed) failed from "
          "(1.375, 0.5, 1.375) to (1.5, 0.5625, 1.5), the polygons are not the cells. To avoid it, move a solid there by a voxel, "
          "or choose another voxel size");

    std::vector<Math::Aabbd> posts{{{0.0, 0.0, 0.0}, {22.0, 0.5, 22.0}}};
    for (int i = 0; i < 400; ++i) posts.push_back({{i % 20 + 1.0, 0.5, i / 20 + 1.0}, {i % 20 + 1.125, 3.0, i / 20 + 1.125}});
    const auto large = BakeNav(HumanSource(posts));
    REQUIRE(large.has_value());
    CHECK(Nav::ParseNavMesh(large->index)->tiles.front().method == "monotone");
    REQUIRE(large->notes.size() == 1);
    CHECK(large->notes.front().ends_with("the usual one (watershed) failed, a region has too many corners. To avoid it, choose another voxel size"));

    const std::string directory = (Work("nav_second_way") / "nav").string();
    REQUIRE(SaveNav(directory, *baked).has_value());
    const auto state = CheckNav(directory, source);
    REQUIRE(state.has_value());
    CHECK(state->stale.empty());
    CHECK(state->notes == std::vector<std::string>{"tile (0, 0) was cut the second way (monotone), so paths over it may be longer; "
                                                   "bake-nav says why and what to do"});
}

// Rounded either way, the surface would be of other solids than the game's.
TEST_CASE("nav bake: a solid between voxels is refused, with the solid") {
    const auto refusal = [](const Aabbd& solid) {
        const auto baked = BakeNav(HumanSource({Ground(4), solid}));
        return baked ? std::string("baked") : baked.error().message + " | " + baked.error().detail;
    };
    const std::string between = "a solid is not on whole voxels: move its sides onto them, or choose a voxel size and height that divide them | ";
    CHECK(refusal({{1, 0, 1}, {2, 1, 2}}) == "baked");
    CHECK(refusal({{1.0625, 0, 1}, {2, 1, 2}}) == between + "(1.0625, 0, 1) to (2, 1, 2)");
    CHECK(refusal({{1, 0.03, 1}, {2, 1, 2}}) == between + "(1, 0.03, 1) to (2, 1, 2)");
    CHECK(refusal({{1, 0, 1.01}, {2, 1, 2}}) == between + "(1, 0, 1.01) to (2, 1, 2)");
    CHECK(refusal({{1, 0, 1}, {2.12, 1, 2}}) == between + "(1, 0, 1) to (2.12, 1, 2)");
    CHECK(refusal({{1, 0, 1}, {2, 0.55, 2}}) == between + "(1, 0, 1) to (2, 0.55, 2)");
    CHECK(refusal({{1, 0, 1}, {2, 1, 2.0625}}) == between + "(1, 0, 1) to (2, 1, 2.0625)");
}

// A map's boxes are floats: 21 times 0.1 is not 2.1 there.
TEST_CASE("nav bake: voxels no binary fraction holds are whole ones too, far from the origin as near it") {
    for (const float first : {0.0F, 21.0F, 639.0F, 4000.0F}) {
        CAPTURE(first);
        const double low = first * 0.1F;
        const double high = (first + 40.0F) * 0.1F;
        NavSource source = HumanSource({{{low, -0.1F, low}, {high, 0.0, high}}});
        source.voxel = {0.1, 0.1};
        const auto baked = BakeNav(source);
        CHECK_MESSAGE(baked.has_value(), (baked ? std::string() : baked.error().message));
    }
}

TEST_CASE("nav tiles: a surface in tiles is the one in a single tile") {
    SUBCASE("a post on the lines") { CheckSplit(HumanSource(Post()), 3, 2); }
    SUBCASE("two steps that meet where four tiles do") { CheckSplit(HumanSource(DiagonalSteps()), 3, 2); }
    SUBCASE("a ledge across the corner of four tiles") { CheckSplit(HumanSource(DiagonalLedge()), 3, 2); }
    SUBCASE("a ceiling across the corner of four tiles") { CheckSplit(HumanSource(DiagonalCeiling()), 3, 2); }
    SUBCASE("steps, ledges, lintels and a wall") { CheckSplit(HumanSource(Mixed()), 2, 4); }
    // A wall whose side is a line: only the tile beyond it holds the wall.
    SUBCASE("a wall beyond a line") { CheckSplit(HumanSource({Ground(8), {{4, 0, 0}, {4.5, 3, 6}}}), 4, 2); }
    SUBCASE("ground below 0") {
        CheckSplit(HumanSource({{{0, -2, 0}, {8, -1, 8}}, {{3, -1, 3}, {5, 1, 5}}}), 4, 2);
    }
    // An L one cell wide once the body's radius is off it, its corner on the lines: two of the tiles have one cell each.
    SUBCASE("a single cell in a tile's corner") {
        NavSource source = HumanSource({{{4, -1, 4}, {10, 0, 5.5}}, {{4, -1, 5.5}, {5.5, 0, 10}}});
        source.voxel.size = 0.5;
        CheckSplit(source, 5, 2);
    }
    // The ground goes on past every tile, and there is a square without one between them.
    SUBCASE("solids where no tile is") {
        const NavSource source = HumanSource(Mixed());
        NavSource sparse = source;
        sparse.tiling = {{{0, 0}, {0, 1}, {2, 0}}, 1.0, 1.0, 2.0};
        const BakedSurface surface = BakeSurface(sparse);
        CHECK(surface.tiles.size() == 3);
        CHECK(PlacesOf(surface) == PlacesOf(BakeSurface(source)));
        CheckSurface(surface);
        CheckPaths(surface, 1000);
    }
}

// Small worlds, so that lines cut off cells and corners of every kind.
TEST_CASE("nav tiles: random worlds in tiles have the same cells, and as many ways") {
    std::uint64_t state = 41;
    const auto next = [&state](const std::uint32_t bound) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<std::uint32_t>((state >> 33) % bound);
    };
    int compared = 0;
    int reached = 0;
    for (int world = 0; world < 100; ++world) {
        CAPTURE(world);
        std::vector<Aabbd> solids{Ground(6)};
        for (std::uint32_t i = 4 + next(10); i > 0; --i) {
            const Math::Vec3d low{0.25 * next(24), 0.25 * next(6), 0.25 * next(24)};
            const Math::Vec3d size{0.25 * (1 + next(8)), 0.25 * (1 + next(6)), 0.25 * (1 + next(8))};
            solids.push_back({low, {std::min(6.0, low.x + size.x), low.y + size.y, std::min(6.0, low.z + size.z)}});
        }
        NavSource source = HumanSource(solids);
        source.voxel = {0.25, 0.125};
        const NavSource parts = Split(source, 1.5, 4);
        // Recast cannot cut a few of them, whole or in parts. Any other refusal is a fault of the tool.
        const auto cut = [](const NavSource& of) {
            const auto baked = BakeNav(of);
            if (!baked) CHECK(baked.error().message.starts_with("Recast could not cut the floor"));
            return baked.has_value();
        };
        const bool both = cut(source) && cut(parts);
        if (!both) continue;
        ++compared;
        const BakedSurface whole = BakeSurface(source);
        const BakedSurface split = BakeSurface(parts);
        CHECK(PlacesOf(split) == PlacesOf(whole));
        CheckLines(split);
        SurfacePoints points(whole, 5);
        Nav::PathSearch search;
        for (int i = 0; i < 50; ++i) {
            const Math::Vec3 start = points.Next();
            const Math::Vec3 goal = points.Next();
            const auto one = Nav::FindPath(whole.mesh, search, start, goal, {0.0F, kSameHeight});
            const auto other = Nav::FindPath(split.mesh, search, start, goal, {0.0F, kSameHeight});
            REQUIRE(one.has_value());
            REQUIRE(other.has_value());
            CHECK(one->end == other->end);
            if (one->end == Nav::PathEnd::Goal) ++reached;
        }
    }
    CHECK(compared > 90);
    CHECK(reached > 1000);
}

// The space between two far squares holds nothing, so it is no part of a tile's size.
TEST_CASE("nav tiles: a tile is as large as what stands in it") {
    NavSource source = HumanSource({Ground(8), {{2560, -1, 0}, {2568, 0, 8}}});
    source.tiling = {{{0, 0}, {20, 0}}, 0.0, 0.0, 128.0};
    const auto baked = BakeNav(source);
    REQUIRE_MESSAGE(baked.has_value(), (baked ? std::string() : baked.error().message));
    CHECK(baked->tiles.size() == 2);
}

TEST_CASE("nav tiles: a tile nobody can stand in is not written") {
    // The second tile has a pole only.
    const BakedSurface surface = BakeSurface(Split(HumanSource({Ground(4), {{6, 0, 1}, {6.25, 4, 1.25}}}), 4, 2));
    REQUIRE(surface.tiles.size() == 1);
    CHECK(surface.tiles.front().at == Nav::NavTileKey{0, 0});
    CHECK(surface.tiles.front().seams.empty());
}

TEST_CASE("nav tiles: a line between voxels is refused") {
    const auto baked = BakeNav(Split(HumanSource({Ground(8)}), 3.0625, 2));
    REQUIRE_FALSE(baked.has_value());
    CHECK(baked.error().code == ErrorCode::BuildRefused);
    CHECK(baked.error().message == "the map's regions do not meet between voxels: choose a voxel size that divides a region's side");
    CHECK(baked.error().detail == "at 3.062500");
}

// 0.5 is not five of a float's 0.1 exactly. The tool writes the seam and the Module takes it.
TEST_CASE("nav tiles: a step of exactly max_step over a line, in voxels no binary fraction holds") {
    const auto steps = [](const double height) {
        NavSource source = HumanSource({{{0, -0.1F, 0}, {4, 0, 4}}, {{2, 0, 0}, {4, height, 4}}});
        source.voxel = {0.1, 0.1};
        return Split(source, 2, 2);
    };
    const BakedSurface surface = BakeSurface(steps(0.5));
    CHECK(surface.tiles.size() == 4);
    CheckLines(surface);
    const auto reaches = [](const BakedSurface& in, const float height) {
        Nav::PathSearch search;
        return Nav::FindPath(in.mesh, search, {1, 0, 1}, {3, height, 1}, {0.0F, 0.05F})->end == Nav::PathEnd::Goal;
    };
    CHECK(reaches(surface, 0.5F));
    CHECK_FALSE(reaches(BakeSurface(steps(0.6F)), 0.6F));
}

TEST_CASE("nav tiles: a column of cells is the tile's of its square, or of the nearest that has one") {
    const NavTiling tiling{{{0, 0}, {1, 1}, {3, 0}}, 1.0, 0.0, 1.0};
    const auto cut = NavParts::TileCut::Of(tiling, {0.125, 0.0625}, {{0, 0, -8}, {48, 4, 24}});
    REQUIRE(cut.has_value());
    // The lines in x are at 16, 24 and 32, that in z at 8.
    CHECK(cut->Owner(0, -8) == 0);
    CHECK(cut->Owner(15, 7) == 0);
    CHECK(cut->Owner(15, 8) == 0);
    CHECK(cut->Owner(16, 7) == 0);
    CHECK(cut->Owner(16, 8) == 1);
    CHECK(cut->Owner(24, 7) == 2);
    CHECK(cut->Owner(24, 8) == 1);
    CHECK(cut->Owner(32, 7) == 2);
    CHECK(cut->Owner(47, 23) == 2);
    const auto volume = cut->VolumeOf(1, 3);
    CHECK(volume.minimum == Math::Vec3i{13, 0, 5});
    CHECK(volume.maximum == Math::Vec3i{35, 4, 24});
}

namespace {

// Two tiles of 4 x 4 cells, one floor each, that meet at x = 4.
std::vector<NavParts::CutTile> TwoTiles(const int heightAcross) {
    std::vector<NavParts::CutTile> tiles(2);
    for (int t = 0; t < 2; ++t) {
        NavParts::CutTile& tile = tiles[static_cast<std::size_t>(t)];
        const int x = 4 * t;
        const int y = t == 0 ? 0 : heightAcross;
        tile.document.at = {t, 0};
        tile.document.vertices = {{x, y, 0}, {x + 4, y, 0}, {x + 4, y, 4}, {x, y, 4}};
        tile.document.polygons = {{0, 1, 2, 3}};
        tile.document.floors = {{0, 1, 2, 3}};
        tile.document.polygonFloors = {{0}};
        tile.regions = {1};
        for (int z = 0; z < 4; ++z) {
            const Math::Vec3i first{3, 0, z};
            const Math::Vec3i second{4, heightAcross, z};
            tile.exits.push_back(t == 0 ? Recast::WalkableExit{first, 1, second} : Recast::WalkableExit{second, 1, first});
        }
    }
    return tiles;
}

Result<std::vector<Nav::NavSeam>> SeamsOf(std::vector<NavParts::CutTile> tiles) {
    const auto cut = NavParts::TileCut::Of({{{0, 0}, {1, 0}}, 0.0, 0.0, 0.5}, {0.125, 0.0625}, {{0, 0, 0}, {8, 60, 4}});
    REQUIRE(cut.has_value());
    if (const auto added = NavParts::AddSeams(tiles, *cut); !added) return GYO::Engine::Base::Err(added.error());
    CHECK(tiles[1].document.seams.empty());
    return tiles[0].document.seams;
}

} // namespace

TEST_CASE("nav seams: cells beside each other that go on are one piece a floor") {
    const std::vector<Nav::NavSeam> whole{{{1, 0}, {{0, 0, {4, 0}, {4, 4}}}}};
    CHECK(SeamsOf(TwoTiles(0)).value() == whole);
    CHECK(SeamsOf(TwoTiles(8)).value() == whole);

    // The first tile's floor in two halves, one a cell higher.
    std::vector<NavParts::CutTile> halves = TwoTiles(0);
    Nav::NavTileDocument& document = halves[0].document;
    document.vertices.insert(document.vertices.end(), {{0, 0, 2}, {4, 0, 2}, {0, 1, 2}, {4, 1, 2}, {4, 1, 4}, {0, 1, 4}});
    document.floors = {{0, 1, 5, 4}, {6, 7, 8, 9}};
    document.polygonFloors = {{0, 1}};
    for (const std::size_t z : {std::size_t{2}, std::size_t{3}}) halves[0].exits[z].from.y = halves[1].exits[z].to.y = 1;
    CHECK(SeamsOf(halves).value() == std::vector<Nav::NavSeam>{{{1, 0}, {{0, 0, {4, 0}, {4, 2}}, {0, 0, {4, 2}, {4, 4}}}}});
    // A cell in the middle that does not go on.
    std::vector<NavParts::CutTile> gap = TwoTiles(0);
    for (NavParts::CutTile& tile : gap) tile.exits.erase(tile.exits.begin() + 1);
    CHECK(SeamsOf(gap).value() == std::vector<Nav::NavSeam>{{{1, 0}, {{0, 0, {4, 0}, {4, 1}}, {0, 0, {4, 2}, {4, 4}}}}});
}

// With too little of what is round it, a tile decides otherwise than its neighbour. Then no seam is better than a wrong one.
TEST_CASE("nav seams: tiles that do not say the same of a cell are refused, with the cell") {
    for (const std::size_t tile : {std::size_t{0}, std::size_t{1}}) {
        std::vector<NavParts::CutTile> tiles = TwoTiles(0);
        tiles[tile].exits.erase(tiles[tile].exits.begin() + 1);
        const auto seams = SeamsOf(tiles);
        REQUIRE_FALSE(seams.has_value());
        CHECK(seams.error().code == ErrorCode::BuildRefused);
        CHECK(seams.error().detail == (tile == 0 ? "tile (0, 0), cell (3, 0, 1)" : "tile (1, 0), cell (4, 0, 1)"));
    }
}

TEST_CASE("nav files: a map folder is baked, read again and known to be out of date after any change") {
    const auto work = Work("nav");
    GridDocument grid = TestGrid();
    for (int y = 0; y < 4; ++y) grid.Set({4, y, 4}, {1, 0});
    const auto saveMap = [&] {
        const auto map = BakeMap(grid);
        REQUIRE(map.has_value());
        REQUIRE(SaveMap((work / "map").string(), Texts(*map)).has_value());
    };
    saveMap();
    Write(work / "map.nav.json", kSettings);
    Write(work / "bodies.json", kBodies);
    const NavInputs inputs{(work / "map").string(), (work / "map.nav.json").string(), (work / "bodies.json").string()};
    const std::string directory = NavBodyDirectory((work / "nav").string(), "human");

    const auto sources = ReadNavSources(inputs);
    REQUIRE(sources.has_value());
    REQUIRE(sources->size() == 1);
    const NavSource* const source = &sources->front();
    // The settings' ground, then the map's one column.
    REQUIRE(source->solids.size() == 2);
    CHECK(source->solids[1].minimum.x == 4.0);
    CHECK(source->solids[1].maximum.y == 4.0);
    const auto baked = BakeNav(*source);
    REQUIRE(baked.has_value());
    REQUIRE(SaveNav(directory, *baked).has_value());
    CHECK(ReadText(directory + "/nav.json") == baked->index);
    REQUIRE(baked->tiles.size() == 1);
    CHECK(ReadText(directory + "/" + baked->tiles[0].file) == baked->tiles[0].text);
    // The same inputs give the same bytes.
    CHECK(BakeNav(*source)->index == baked->index);

    const auto stale = [&]() -> std::vector<std::string> {
        const auto now = ReadNavSources(inputs);
        REQUIRE(now.has_value());
        const auto state = CheckNav(directory, now->front());
        REQUIRE(state.has_value());
        CHECK(state->notes.empty());
        return state->stale;
    };
    CHECK(stale().empty());
    Write(work / "map.nav.json", kSettings + "\n");
    CHECK(stale() == std::vector<std::string>{"the settings or the body table changed"});
    Write(work / "map.nav.json", kSettings);
    Write(work / "bodies.json", Replaced(kBodies, "1.8", "1.7"));
    CHECK(stale() == std::vector<std::string>{"the settings or the body table changed"});
    Write(work / "bodies.json", kBodies);
    CHECK(stale().empty());
    Write(directory + "/nav.json", Replaced(baked->index, std::string(kNavBuildVersion), "voxel_map_editor nav 0"));
    CHECK(stale() == std::vector<std::string>{"it was baked by 'voxel_map_editor nav 0', this is 'voxel_map_editor nav 3'"});
    Write(directory + "/nav.json", baked->index);
    grid.Set({6, 0, 6}, {1, 0});
    saveMap();
    CHECK(stale() == std::vector<std::string>{"the map changed"});

    // A bake over the old data removes the tile the new index does not name; a tile changed by hand is refused.
    const auto again = BakeNav(ReadNavSources(inputs)->front());
    REQUIRE(again.has_value());
    REQUIRE(SaveNav(directory, *again).has_value());
    CHECK_FALSE(std::filesystem::exists(directory + "/" + baked->tiles[0].file));
    CHECK(stale().empty());

    // Also over an index of a format no longer read. Of what it lists only this tool's names go, and what it does not
    // list stays.
    const std::string old = "tiles/t_-1_0_0123456789abcdef.json";
    const std::string unlisted = "tiles/t_0_0_fedcba9876543210.json";
    const std::vector<std::string> others{"tiles/t_0_0_0123.json",  "tiles/t_0_0_0123456789abcdef.json.bak", "tiles/t_0_0123456789abcdef.json",
                                          "tiles/notes.json",       "tiles/t_0_0_0123456789ABCDEF.json",     "t_0_0_0123456789abcdef.json",
                                          "tiles/../t_kept_0.json"};
    std::string listed = "{\"version\": 0, \"tiles\": [{\"file\": \"" + old + "\"}";
    for (const std::string& file : others) listed += ", {\"file\": \"" + file + "\"}";
    Write(directory + "/nav.json", listed + "]}");
    for (const std::string& file : others) Write(directory + "/" + file, "kept");
    Write(directory + "/" + old, "gone");
    Write(directory + "/" + unlisted, "kept");
    const auto removed = SaveNav(directory, *again);
    REQUIRE(removed.has_value());
    CHECK(*removed == std::vector<std::string>{old});
    CHECK_FALSE(std::filesystem::exists(directory + "/" + old));
    CHECK(ReadText(directory + "/" + unlisted) == "kept");
    for (const std::string& file : others) CHECK_MESSAGE(ReadText(directory + "/" + file) == "kept", file);
    Write(directory + "/" + again->tiles[0].file, again->tiles[0].text + " ");
    const auto changed = CheckNav(directory, ReadNavSources(inputs)->front());
    REQUIRE_FALSE(changed.has_value());
    CHECK(changed.error().code == ErrorCode::BuildRefused);
}

TEST_CASE("nav files: inputs that do not fit together are refused") {
    const auto work = Work("nav_refused");
    GridDocument grid = TestGrid();
    grid.Set({0, 0, 0}, {1, 0});
    const auto map = BakeMap(grid);
    REQUIRE(map.has_value());
    REQUIRE(SaveMap((work / "map").string(), Texts(*map)).has_value());
    Write(work / "map.nav.json", kSettings);
    Write(work / "bodies.json", kBodies);
    NavInputs inputs{(work / "map").string(), (work / "map.nav.json").string(), (work / "bodies.json").string()};
    Write(work / "map.nav.json", Replaced(kSettings, "\"human\"", "\"human\", \"giant\""));
    const auto body = ReadNavSources(inputs);
    REQUIRE_FALSE(body.has_value());
    CHECK(body.error().code == ErrorCode::InvalidNavSettings);
    CHECK(body.error().detail == "bodies[1]");
    inputs.settings += ".none";
    CHECK(ReadNavSources(inputs).error().code == ErrorCode::ReadFailed);
}

// Two regions, 128 cells each, with a platform over the line between them.
TEST_CASE("nav files: a tile for each region of the map, and a surface for each body of the settings") {
    const auto work = Work("nav_regions");
    GridDocument grid = TestGrid();
    for (int x = 124; x < 132; ++x) {
        for (int z = 0; z < 8; ++z) grid.Set({x, 0, z}, {1, 0});
    }
    const auto saveMap = [&] {
        const auto map = BakeMap(grid);
        REQUIRE(map.has_value());
        REQUIRE(SaveMap((work / "map").string(), Texts(*map)).has_value());
    };
    saveMap();
    Write(work / "map.nav.json", Replaced(kSettings, "\"human\"", "\"human\", \"wide\""));
    Write(work / "bodies.json", Replaced(kBodies, "0.5}", "0.5}, {\"name\": \"wide\", \"radius\": 0.5, \"height\": 1.8, \"max_step\": 0.5}"));
    const NavInputs inputs{(work / "map").string(), (work / "map.nav.json").string(), (work / "bodies.json").string()};
    const auto sources = ReadNavSources(inputs);
    REQUIRE(sources.has_value());
    REQUIRE(sources->size() == 2);
    CHECK((*sources)[0].tiling.tiles == std::vector<Nav::NavTileKey>{{0, 0}, {1, 0}});
    CHECK((*sources)[0].tiling.side == 128.0 * grid.cellSize);

    std::vector<std::size_t> cells;
    for (const NavSource& source : *sources) {
        CAPTURE(source.body.name);
        const BakedSurface surface = BakeSurface(source);
        REQUIRE(surface.tiles.size() == 2);
        CHECK(surface.tiles[0].seams.size() == 1);
        CHECK(surface.mesh.Body() == source.body);
        CheckSurface(surface);
        CheckLines(surface);
        cells.push_back(surface.cells.All().size());
    }
    CHECK((*sources)[1].body.radius == 0.5F);
    CHECK(cells[1] < cells[0]);

    // A region that is gone takes its tile with it.
    const std::string directory = NavBodyDirectory((work / "nav").string(), "human");
    const auto two = BakeNav(sources->front());
    REQUIRE(two.has_value());
    REQUIRE(SaveNav(directory, *two).has_value());
    CHECK(CheckNav(directory, sources->front())->stale.empty());
    for (int x = 128; x < 132; ++x) {
        for (int z = 0; z < 8; ++z) grid.Set({x, 0, z}, {});
    }
    saveMap();
    const auto fewer = ReadNavSources(inputs);
    REQUIRE(fewer.has_value());
    CHECK(CheckNav(directory, fewer->front())->stale == std::vector<std::string>{"the map changed"});
    const auto one = BakeNav(fewer->front());
    REQUIRE(one.has_value());
    CHECK(one->tiles.size() == 1);
    const auto removed = SaveNav(directory, *one);
    REQUIRE(removed.has_value());
    CHECK(*removed == std::vector<std::string>{two->tiles[0].file, two->tiles[1].file});
}

#if defined(GYO_SHIPPED_MAPS)
// The game's test reads the same example: these settings are what it writes, and these boxes are where they stand in it.
TEST_CASE("nav settings: a door and a chest turned 37 degrees are held by the solids read of them, and by no voxel more") {
    const auto example = Json::Parse(ReadText(GYO_TURNED_SOLIDS));
    REQUIRE(example.has_value());
    const auto root = example->Root().AsObject();
    std::string written;
    Json::Writer writer(written);
    Json::WriteValue(writer, *root->Find("settings"));
    REQUIRE(writer.Finish().has_value());
    const auto settings = ParseNavSettings(written);
    REQUIRE(settings.has_value());
    const auto standing = root->Find("standing")->AsArray();
    // The floor is first, and stands nowhere in the example.
    REQUIRE(settings->solids.size() == standing->Size() + 1);
    std::size_t next = 1;
    const auto axes = [](const Json::Value& value) {
        std::vector<double> read;
        const auto array = value.AsArray();
        for (const Json::Value axis : *array) read.push_back(axis.AsDouble().value());
        return read;
    };
    const std::vector<double> units{settings->voxel.size, settings->voxel.height, settings->voxel.size};
    for (const Json::Value item : *standing) {
        const std::vector<double> low = axes(*item.AsObject()->Find("min")), high = axes(*item.AsObject()->Find("max"));
        const Aabbd& solid = settings->solids.at(next++);
        const std::vector<double> from{solid.minimum.x, solid.minimum.y, solid.minimum.z}, to{solid.maximum.x, solid.maximum.y, solid.maximum.z};
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const double unit = units[axis] + 0.001;
            CHECK_MESSAGE((from[axis] <= low.at(axis) + 0.001 && to[axis] >= high.at(axis) - 0.001), "[nr-turned] not held: " << next - 1 << ", axis " << axis);
            CHECK_MESSAGE((from[axis] > low.at(axis) - unit && to[axis] < high.at(axis) + unit), "[nr-turned] too large: " << next - 1 << ", axis " << axis);
        }
    }
}

NavSource Shipped(const std::string& map) {
    auto sources = ReadNavSources({GYO_SHIPPED_MAPS "/" + map, GYO_SHIPPED_MAP_SETTINGS "/" + map + ".nav.json", GYO_SHIPPED_MAP_BODIES});
    REQUIRE_MESSAGE(sources.has_value(), (sources ? std::string() : GYO::Engine::Base::Describe(sources.error())));
    return std::move(sources->front());
}

// Maps as they ship, with their own settings: what the bake promises, and how long the paths are.
void CheckShipped(const std::string& map, const int baselinePairs) {
    const BakedSurface surface = BakeSurface(Shipped(map));
    CheckSurface(surface);
    CheckPaths(surface, 1000);

    SurfacePoints points(surface, 23);
    Nav::PathSearch search;
    std::vector<double> ratios;
    for (int i = 0; i < baselinePairs; ++i) {
        const Math::Vec3 start = points.Next();
        const Math::Vec3 goal = points.Next();
        if (!surface.cells.Joined(start, goal)) continue;
        const auto path = Nav::FindPath(surface.mesh, search, start, goal, {0.0F, kSameHeight});
        REQUIRE(path.has_value());
        REQUIRE(path->end == Nav::PathEnd::Goal);
        const double shortest = BaselineLength(surface.cells, start, goal);
        if (shortest > 0.0) ratios.push_back(LengthOf(*path) / shortest);
    }
    std::sort(ratios.begin(), ratios.end());
    REQUIRE(static_cast<int>(ratios.size()) > baselinePairs / 2);
    const auto longer = std::count_if(ratios.begin(), ratios.end(), [](const double ratio) { return ratio > 1.1; });
    MESSAGE(map << ": path length / shortest: median " << ratios[ratios.size() / 2] << ", p95 " << ratios[ratios.size() * 95 / 100] << ", most "
                << ratios.back() << "; over 1.1: " << longer << " of " << ratios.size());
    // The declaration's limit (navigation-declaration.zh-Hant.md, section 8).
    CHECK(static_cast<double>(longer) <= 0.05 * static_cast<double>(ratios.size()));
}

// The boxes an author wrote by hand until the game wrote the settings, already on whole voxels.
TEST_CASE("nav settings: of the maps that ship, the solids are those written by hand before, and the training arena's surface is the same bytes") {
    const std::vector<std::pair<std::string, std::vector<Aabbd>>> byHand{
        {"pvp_arena",
         {{{0, -1, 0}, {20, 0, 20}}, {{14, 0, 3.875}, {15, 2.125, 4.125}}, {{13.875, 0, 3}, {14.125, 2.125, 4}},
          {{2.125, 0, 15.75}, {2.875, 1.8125, 16.25}}, {{7.625, 0, 15.75}, {8.375, 1.8125, 16.25}},
          {{14.375, 0, 15.75}, {15.625, 2.4375, 16.25}}, {{16, 0, 3.875}, {16.375, 1.75, 4.125}}}},
        {"kiriyu_extraction_250m",
         {{{102.375, 11.5, 103.375}, {103.625, 13.9375, 104.625}}, {{97.375, 11.5, 204.375}, {98.625, 13.9375, 205.625}},
          {{120.5, 11.5, 205.5}, {123.5, 17.5, 208.5}}, {{103.25, 11.5, 83.5}, {104, 12.125, 84.5}},
          {{130.25, 11.5, 207.5}, {131, 12.125, 208.5}}, {{179.5, 11.5, 148.25}, {180.5, 12.125, 149}},
          {{39.75, 11.5, 79}, {40.75, 12.125, 79.75}}, {{100.5, 0.5, 163.5}, {101.25, 1.125, 164.5}},
          {{44.5, 0.5, 119.5}, {45.25, 1.125, 120.5}}, {{103.75, 0.5, 92.375}, {104.5, 1, 93.625}},
          {{197.375, 0.5, 43}, {198.625, 1, 43.75}}}}};
    for (const auto& [map, boxes] : byHand) {
        const auto settings = ParseNavSettings(ReadText(GYO_SHIPPED_MAP_SETTINGS "/" + map + ".nav.json"));
        REQUIRE_MESSAGE(settings.has_value(), map);
        const auto sides = [](const Aabbd& box) {
            return std::tuple(box.minimum.x, box.minimum.y, box.minimum.z, box.maximum.x, box.maximum.y, box.maximum.z);
        };
        CHECK_MESSAGE(std::ranges::is_permutation(settings->solids, boxes, {}, sides, sides), "[nr-convert] " << map);
    }
    const auto baked = BakeNav(Shipped("pvp_arena"));
    REQUIRE(baked.has_value());
    const std::string directory = NavBodyDirectory(GYO_SHIPPED_MAPS "/pvp_arena/nav", "medium");
    CHECK_MESSAGE(ReadText(directory + "/nav.json") == baked->index, "[nr-convert] the index");
    for (const BakedTile& tile : baked->tiles) CHECK_MESSAGE(ReadText(directory + "/" + tile.file) == tile.text, "[nr-convert] " << tile.file);
}

TEST_CASE("nav bake: the training arena: the surface, the paths, and their length against the shortest") { CheckShipped("pvp_arena", 400); }

// Stairs, slopes of steps and trees: 1,250 polygons over floors of many heights.
TEST_CASE("nav bake: the biome: the surface, the paths, and their length against the shortest") { CheckShipped("biome", 400); }

TEST_CASE("nav tiles: the biome in four tiles is the biome in one") { CheckSplit(Shipped("biome"), 32, 2); }
#endif
