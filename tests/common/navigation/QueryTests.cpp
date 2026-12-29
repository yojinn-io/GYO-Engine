#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "engine/navigation/NavMesh.hpp"

// NearestPoint and FindPath (navigation.zh-Hant.md) on surfaces drawn as squares of 1 x 1, whose answers are worked out
// by hand, and on random drawings against a flood fill.

using namespace GYO::Engine;
using namespace GYO::Engine::Navigation;

namespace {

// Rows from the largest z down, as a map lies on a sheet; '.' is no floor, a digit a floor of that height. Squares
// side by side share their corners when they have the same height there. Each square is its own floor.
using Drawing = std::vector<std::string>;

struct Surface final {
    NavMeshDocument index;
    NavTileDocument tile;
};

Surface Draw(const Drawing& rows) {
    Surface surface;
    surface.index.horizontalUnit = 1.0F;
    surface.index.verticalUnit = 1.0F;
    surface.index.tiles.push_back({});
    std::map<std::vector<std::int32_t>, std::uint32_t> known;
    for (std::size_t row = 0; row < rows.size(); ++row) {
        const auto z = static_cast<std::int32_t>(rows.size() - 1 - row);
        for (std::size_t column = 0; column < rows[row].size(); ++column) {
            if (rows[row][column] == '.') continue;
            const std::int32_t height = rows[row][column] - '0';
            const auto x = static_cast<std::int32_t>(column);
            NavPolygon polygon;
            for (const auto& [cornerX, cornerZ] : {std::pair{x, z}, {x + 1, z}, {x + 1, z + 1}, {x, z + 1}}) {
                const auto found = known.try_emplace({cornerX, height, cornerZ}, static_cast<std::uint32_t>(surface.tile.vertices.size()));
                if (found.second) surface.tile.vertices.push_back({cornerX, height, cornerZ});
                polygon.push_back(found.first->second);
            }
            surface.tile.polygonFloors.push_back({static_cast<std::uint32_t>(surface.tile.floors.size())});
            surface.tile.floors.push_back(polygon);
            surface.tile.polygons.push_back(polygon);
        }
    }
    return surface;
}

NavMesh Build(const Surface& surface) {
    const NavTileDocument* const tiles[] = {&surface.tile};
    auto mesh = NavMesh::Build(surface.index, tiles);
    REQUIRE(mesh.has_value());
    return std::move(*mesh);
}

// The same squares in tiles of side x side, with seams where two squares of different tiles are beside each other and no
// more than 1 apart in height.
struct TiledSurface final {
    NavMeshDocument index;
    std::vector<NavTileDocument> tiles;
};

TiledSurface DrawTiles(const Drawing& rows, const std::int32_t side) {
    TiledSurface surface;
    surface.index.horizontalUnit = 1.0F;
    surface.index.verticalUnit = 1.0F;
    surface.index.body.maxStep = 1.0F;
    // By square (x, z): the tile it is in, by number, its polygon there, and its height.
    struct Square final {
        std::size_t tile = 0;
        std::uint32_t polygon = 0;
        std::int32_t height = 0;
    };
    std::map<std::pair<std::int32_t, std::int32_t>, Square> squares;
    const auto columns = static_cast<std::int32_t>(rows.front().size());
    const auto depth = static_cast<std::int32_t>(rows.size());
    for (std::int32_t tileX = 0; tileX * side < columns; ++tileX) {
        for (std::int32_t tileZ = 0; tileZ * side < depth; ++tileZ) {
            Drawing part = rows;
            for (std::int32_t z = 0; z < depth; ++z) {
                for (std::int32_t x = 0; x < columns; ++x) {
                    if (x / side != tileX || z / side != tileZ) part[static_cast<std::size_t>(depth - 1 - z)][static_cast<std::size_t>(x)] = '.';
                }
            }
            NavTileDocument tile = Draw(part).tile;
            if (tile.polygons.empty()) continue;
            tile.at = {tileX, tileZ};
            for (std::uint32_t polygon = 0; polygon < tile.polygons.size(); ++polygon) {
                const Math::Vec3i corner = tile.vertices[tile.polygons[polygon][0]];
                squares[{corner.x, corner.z}] = {surface.tiles.size(), polygon, corner.y};
            }
            surface.index.tiles.push_back({tile.at, {}, {}, {}});
            surface.tiles.push_back(std::move(tile));
        }
    }
    std::map<std::pair<std::size_t, NavTileKey>, std::vector<NavSeamPiece>> seams;
    for (const auto& entry : squares) {
        const Square& square = entry.second;
        const auto [x, z] = entry.first;
        const auto join = [&squares, &square, &surface, &seams](const std::pair<std::int32_t, std::int32_t>& beside, const Math::Vec2i from,
                                                                const Math::Vec2i to) {
            const auto other = squares.find(beside);
            if (other == squares.end() || other->second.tile == square.tile || std::abs(other->second.height - square.height) > 1) return;
            seams[{square.tile, surface.tiles[other->second.tile].at}].push_back({square.polygon, other->second.polygon, from, to});
        };
        join({x + 1, z}, {x + 1, z}, {x + 1, z + 1});
        join({x, z + 1}, {x + 1, z + 1}, {x, z + 1});
    }
    for (auto& [between, pieces] : seams) surface.tiles[between.first].seams.push_back({between.second, std::move(pieces)});
    return surface;
}

NavMesh Build(const TiledSurface& surface) {
    std::vector<const NavTileDocument*> tiles;
    for (const NavTileDocument& tile : surface.tiles) tiles.push_back(&tile);
    auto mesh = NavMesh::Build(surface.index, tiles);
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? std::string() : mesh.error().message + " " + mesh.error().detail));
    return std::move(*mesh);
}

std::string Text(const Math::Vec3& point) {
    const auto number = [](const float value) {
        std::string text = std::to_string(value);
        text.erase(text.find_last_not_of('0') + 1);
        if (text.back() == '.') text.pop_back();
        return text;
    };
    return number(point.x) + "," + number(point.y) + "," + number(point.z);
}

std::string Text(const Path& path) {
    std::string text = ToString(path.end);
    for (const Math::Vec3& point : path.points) text += " " + Text(point);
    return text;
}

std::string Find(const NavMesh& mesh, const Math::Vec3 start, const Math::Vec3 goal, const SearchReach reach = {}, const PathOptions& options = {}) {
    PathSearch search;
    const auto path = FindPath(mesh, search, start, goal, reach, options);
    return path ? Text(*path) : ToString(path.error().code);
}

std::string Nearest(const NavMesh& mesh, const Math::Vec3 point, const SearchReach reach) {
    const auto nearest = NearestPoint(mesh, point, reach);
    if (!nearest) return ToString(nearest.error().code);
    return *nearest ? Text(**nearest) : "nothing";
}

constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();

} // namespace

TEST_CASE("nearest point: on the surface, beside it and above it, within reach") {
    const NavMesh mesh = Build(Draw({"00"}));
    CHECK(Nearest(mesh, {0.5F, 0, 0.5F}, {}) == "0.5,0,0.5");
    CHECK(Nearest(mesh, {2, 0, 1}, {}) == "2,0,1");
    CHECK(Nearest(mesh, {2.5F, 0, 0.5F}, {}) == "nothing");
    CHECK(Nearest(mesh, {2.5F, 0, 0.5F}, {0.5F, 0}) == "2,0,0.5");
    CHECK(Nearest(mesh, {2.5F, 0, 0.5F}, {0.49F, 9}) == "nothing");
    CHECK(Nearest(mesh, {5, 0, 5}, {5, 0}) == "2,0,1");
    CHECK(Nearest(mesh, {5, 0, 5}, {4.9F, 0}) == "nothing");
    CHECK(Nearest(mesh, {1, 2, 0.5F}, {0, 2}) == "1,0,0.5");
    CHECK(Nearest(mesh, {1, -2, 0.5F}, {0, 2}) == "1,0,0.5");
    CHECK(Nearest(mesh, {1, 2, 0.5F}, {9, 1.9F}) == "nothing");
}

TEST_CASE("nearest point: the shortest distance wins, whichever polygon comes first") {
    // A floor at 0 and one at 3, two apart.
    const NavMesh mesh = Build(Draw({"0..3"}));
    CHECK(Nearest(mesh, {1.5F, 0, 0.5F}, {9, 9}) == "1,0,0.5");
    CHECK(Nearest(mesh, {1.5F, 3, 0.5F}, {9, 9}) == "3,3,0.5");
}

TEST_CASE("nearest point: in whichever tile it is, as far as the reach goes and no farther") {
    const NavMesh mesh = Build(DrawTiles({"0000", "0000"}, 2));
    CHECK(Nearest(mesh, {3.5F, 0, 0.5F}, {}) == "3.5,0,0.5");
    CHECK(Nearest(mesh, {5, 0, 0.5F}, {1, 0}) == "4,0,0.5");
    CHECK(Nearest(mesh, {5, 0, 0.5F}, {0.9F, 0}) == "nothing");
    CHECK(Nearest(mesh, {-1, 0, 0.5F}, {1, 0}) == "0,0,0.5");
    CHECK(Nearest(mesh, {0.5F, 0, 3}, {1, 0}) == "0.5,0,2");
    CHECK(Nearest(mesh, {0.5F, 0, -1}, {1, 0}) == "0.5,0,0");
}

TEST_CASE("nearest point: a sloping polygon answers with its height there") {
    Surface surface = Draw({"0"});
    for (Math::Vec3i& vertex : surface.tile.vertices) vertex.y = vertex.x * 2;
    const NavMesh mesh = Build(surface);
    CHECK(Nearest(mesh, {0.25F, 0, 0.75F}, {0, 1}) == "0.25,0.5,0.75");
    CHECK(Nearest(mesh, {0.75F, 0, 0.25F}, {0, 2}) == "0.75,1.5,0.25");
    CHECK(Nearest(mesh, {1.5F, 2, 0.25F}, {1, 0}) == "1,2,0.25");
}

TEST_CASE("nearest point: beside every side of a polygon, the last to the first too") {
    Surface surface = Draw({"0"});
    surface.tile.polygons = surface.tile.floors = {{0, 1, 2}};
    CHECK(Nearest(Build(surface), {0, 0, 1}, {1, 0}) == "0.5,0,0.5");
    // In the rectangle the polygon lies within, and still too far from it.
    CHECK(Nearest(Build(surface), {0, 0, 1}, {0.5F, 0}) == "nothing");
}

TEST_CASE("nearest point: a side straight up is only a point from above") {
    Surface surface = Draw({"0"});
    surface.tile.polygons[0].insert(surface.tile.polygons[0].begin(), 4);
    surface.tile.floors = surface.tile.polygons;
    surface.tile.vertices.push_back({0, 2, 0});
    CHECK(Nearest(Build(surface), {2, 0, 0.5F}, {1, 0}) == "1,0,0.5");
}

namespace {

// Stairs: one polygon 4 long going from height 0 to 3, over floors 1 long at 0, 1, 2 and 3.
Surface Stairs() {
    Surface surface = Draw({"0123"});
    const auto vertex = [&](const Math::Vec3i& at) {
        surface.tile.vertices.push_back(at);
        return static_cast<std::uint32_t>(surface.tile.vertices.size() - 1);
    };
    surface.tile.polygons = {{vertex({0, 0, 0}), vertex({4, 3, 0}), vertex({4, 3, 1}), vertex({0, 0, 1})}};
    surface.tile.polygonFloors = {{0, 1, 2, 3}};
    return surface;
}

} // namespace

TEST_CASE("nearest point: the height is the floor's, and reach is measured from it") {
    const NavMesh mesh = Build(Stairs());
    // The polygon is at 0.75 there.
    CHECK(Nearest(mesh, {1, 0, 0.5F}, {0, 0}) == "1,0,0.5");
    CHECK(Nearest(mesh, {1.25F, 1, 0.5F}, {0, 0}) == "1.25,1,0.5");
    CHECK(Nearest(mesh, {3.5F, 2.625F, 0.5F}, {0, 0.25F}) == "nothing");
    CHECK(Nearest(mesh, {3.5F, 2.625F, 0.5F}, {0, 0.375F}) == "3.5,3,0.5");
    CHECK(Nearest(mesh, {4.5F, 3, 0.5F}, {0.5F, 0}) == "4,3,0.5");
}

TEST_CASE("nearest point: where two floors meet, the nearer in height, and the first of two as near") {
    const NavMesh mesh = Build(Stairs());
    CHECK(Nearest(mesh, {2, 1, 0.5F}, {0, 5}) == "2,1,0.5");
    CHECK(Nearest(mesh, {2, 1.75F, 0.5F}, {0, 5}) == "2,2,0.5");
    CHECK(Nearest(mesh, {2, 1.5F, 0.5F}, {0, 5}) == "2,1,0.5");
    CHECK(Nearest(mesh, {2, 9, 0.5F}, {0, 9}) == "2,2,0.5");
}

TEST_CASE("nearest point: a floor reaches to all of its corners") {
    // One polygon over a floor at 0 and, in front of it, one at 3.
    Surface surface = Draw({"0", "3"});
    surface.tile.vertices.push_back({0, 0, 0});
    surface.tile.vertices.push_back({1, 0, 0});
    const auto front = static_cast<std::uint32_t>(surface.tile.vertices.size() - 2);
    surface.tile.polygons = {{front, front + 1, surface.tile.floors[0][2], surface.tile.floors[0][3]}};
    surface.tile.polygonFloors = {{0, 1}};
    const NavMesh mesh = Build(surface);
    CHECK(Nearest(mesh, {0.125F, 0, 1.125F}, {0, 9}) == "0.125,0,1.125");
    CHECK(Nearest(mesh, {0.875F, 0, 1.875F}, {0, 9}) == "0.875,0,1.875");
}

TEST_CASE("nearest point: over a place no floor is under, the floor nearest sideways") {
    Surface surface = Stairs();
    surface.tile.polygonFloors = {{0, 3}};
    const NavMesh mesh = Build(surface);
    CHECK(Nearest(mesh, {1.5F, 3, 0.5F}, {0, 9}) == "1.5,0,0.5");
    CHECK(Nearest(mesh, {2.75F, 0, 0.5F}, {0, 9}) == "2.75,3,0.5");
}

TEST_CASE("nearest point: a question that is not one") {
    const NavMesh mesh = Build(Draw({"0"}));
    CHECK(Nearest(mesh, {kNan, 0, 0}, {1, 1}) == "InvalidQuery");
    CHECK(Nearest(mesh, {0, kInfinity, 0}, {1, 1}) == "InvalidQuery");
    CHECK(Nearest(mesh, {0, 0, 0}, {-1, 1}) == "InvalidQuery");
    CHECK(Nearest(mesh, {0, 0, 0}, {1, kNan}) == "InvalidQuery");
    CHECK(Nearest(mesh, {0, 0, 0}, {kInfinity, 1}) == "InvalidQuery");
}

TEST_CASE("path: straight where nothing is in the way") {
    const NavMesh mesh = Build(Draw({"000", "000", "000"}));
    CHECK(Find(mesh, {0.5F, 0, 0.5F}, {0.75F, 0, 0.25F}) == "Goal 0.5,0,0.5 0.75,0,0.25");
    const NavMesh row = Build(Draw({"000"}));
    CHECK(Find(row, {0.25F, 0, 0.125F}, {2.75F, 0, 0.75F}) == "Goal 0.25,0,0.125 2.75,0,0.75");
    CHECK(Find(row, {2.75F, 0, 0.75F}, {0.25F, 0, 0.125F}) == "Goal 2.75,0,0.75 0.25,0,0.125");
    // Along the shared sides and through corners.
    CHECK(Find(mesh, {0, 0, 1}, {3, 0, 1}) == "Goal 0,0,1 3,0,1");
    CHECK(Find(mesh, {0, 0, 0}, {3, 0, 3}) == "Goal 0,0,0 3,0,3");
    CHECK(Find(mesh, {0.5F, 0, 0.5F}, {0.5F, 0, 0.5F}) == "Goal 0.5,0,0.5");
}

TEST_CASE("path: turns at the inner corner of an L, both ways, and its length is the sum") {
    const NavMesh mesh = Build(Draw({"0..", "0..", "000"}));
    CHECK(Find(mesh, {0.5F, 0, 2.5F}, {2.5F, 0, 0.5F}) == "Goal 0.5,0,2.5 1,0,1 2.5,0,0.5");
    CHECK(Find(mesh, {2.5F, 0, 0.5F}, {0.5F, 0, 2.5F}) == "Goal 2.5,0,0.5 1,0,1 0.5,0,2.5");
    PathSearch search;
    const auto path = FindPath(mesh, search, {0.5F, 0, 2.5F}, {2.5F, 0, 0.5F}, {});
    REQUIRE(path.has_value());
    CHECK(path->length == doctest::Approx(std::sqrt(0.25 + 2.25) + std::sqrt(2.25 + 0.25)));
    // A Z turns once to each side.
    CHECK(Find(Build(Draw({".00", ".0.", "00."})), {0.25F, 0, 0.5F}, {2.75F, 0, 2.5F}) == "Goal 0.25,0,0.5 1,0,1 2,0,2 2.75,0,2.5");
}

TEST_CASE("path: along the line of a side straight, not to a farther corner and back") {
    CHECK(Find(Build(Draw({"0..", ".00", "..0"})), {2, 0, 1.5F}, {2, 0, 0}) == "Goal 2,0,1.5 2,0,0");
    CHECK(Find(Build(Draw({"0.", "00"})), {2, 0, 1}, {0.5F, 0, 1}) == "Goal 2,0,1 1,0,1 0.5,0,1");
}

namespace {

// An L whose corner (1, 1) is a vertex of three polygons at 0; under each lies a floor of another height.
Surface UnevenL() {
    Surface surface = Draw({"0..", "0..", "000"});
    // By row from the top: the two of the arm, the corner's, and the two beside it.
    constexpr std::int32_t kHeights[] = {0, 0, 1, 2, 3};
    for (std::size_t floor = 0; floor < surface.tile.floors.size(); ++floor) {
        for (std::uint32_t& vertex : surface.tile.floors[floor]) {
            Math::Vec3i at = surface.tile.vertices[vertex];
            at.y = kHeights[floor];
            surface.tile.vertices.push_back(at);
            vertex = static_cast<std::uint32_t>(surface.tile.vertices.size() - 1);
        }
    }
    return surface;
}

} // namespace

TEST_CASE("path: ends on the floor asked for where it turns at the goal itself") {
    const NavMesh mesh = Build(UnevenL());
    for (const float height : {0.0F, 1.0F, 2.0F}) {
        PathSearch search;
        const auto path = FindPath(mesh, search, {0.5F, 0, 2.5F}, {1, height, 1}, {});
        REQUIRE(path.has_value());
        CHECK(Text(*path) == "Goal 0.5,0,2.5 " + Text(Math::Vec3{1, height, 1}));
        CHECK(path->length == doctest::Approx(std::sqrt(0.25 + 2.25)));
    }
    CHECK(Find(mesh, {1, 2, 1}, {1, 1, 1}) == "Goal 1,2,1");
}

TEST_CASE("path: starts, turns and ends on the floor, whatever the height of the polygons") {
    Surface surface = UnevenL();
    const auto corner = [&](const std::int32_t height) {
        for (const std::uint32_t vertex : surface.tile.polygons[2]) {
            Math::Vec3i& at = surface.tile.vertices[vertex];
            if (at.x == 1 && at.z == 1) at.y = height;
        }
        PathSearch search;
        const NavMesh mesh = Build(surface);
        const auto path = FindPath(mesh, search, {0.5F, 0, 2.5F}, {2.5F, 3, 0.5F}, {});
        REQUIRE(path.has_value());
        // Sideways: the same whatever the heights it goes over.
        CHECK(path->length == doctest::Approx(std::sqrt(0.25 + 2.25) + std::sqrt(2.25 + 0.25)));
        return Text(*path);
    };
    CHECK(corner(0) == "Goal 0.5,0,2.5 1,0,1 2.5,3,0.5");
    CHECK(corner(1) == "Goal 0.5,0,2.5 1,1,1 2.5,3,0.5");
    CHECK(corner(2) == "Goal 0.5,0,2.5 1,2,1 2.5,3,0.5");
    CHECK(corner(9) == "Goal 0.5,0,2.5 1,2,1 2.5,3,0.5");
}

TEST_CASE("path: goes round a hole by the shorter side") {
    const NavMesh mesh = Build(Draw({"00000", "0...0", "0...0", "00000"}));
    CHECK(Find(mesh, {0.5F, 0, 1.25F}, {4.5F, 0, 1.25F}) == "Goal 0.5,0,1.25 1,0,1 4,0,1 4.5,0,1.25");
    CHECK(Find(mesh, {0.5F, 0, 2.75F}, {4.5F, 0, 2.75F}) == "Goal 0.5,0,2.75 1,0,3 4,0,3 4.5,0,2.75");
}

// Entering each square at the point nearest to where the last was entered, the slanting way under the hole would count as
// longer than the one over it, which is 4.13 long.
TEST_CASE("path: takes the slanting way when it is the shorter") {
    const NavMesh mesh = Build(Draw({"0000", "00.0", "0000"}));
    const auto length = [&](const Math::Vec3 start, const Math::Vec3 goal) {
        PathSearch search;
        const auto path = FindPath(mesh, search, start, goal, {});
        REQUIRE(path.has_value());
        return path->length;
    };
    const double shortest = std::sqrt(1.5 * 1.5 + 1.5 * 1.5) + std::sqrt(1.5 * 1.5 + 0.5 * 0.5);
    CHECK(length({0.5F, 0, 2.5F}, {3.5F, 0, 0.5F}) == doctest::Approx(shortest));
    CHECK(length({3.5F, 0, 0.5F}, {0.5F, 0, 2.5F}) == doctest::Approx(shortest));
}

// The square at (1, 2) is entered from the left at its corner (1, 2), and from below at its corner (2, 2): the longer way
// so far, and the shorter in all.
TEST_CASE("path: of two ways to a polygon keeps the one shorter in all, not the one shorter so far") {
    const NavMesh mesh = Build(Draw({"0000", "00.0", "0..0"}));
    PathSearch search;
    const auto path = FindPath(mesh, search, {0.5F, 0, 0.5F}, {3.5F, 0, 0.5F}, {});
    REQUIRE(path.has_value());
    CHECK(path->length == doctest::Approx(std::sqrt(1.5 * 1.5 + 1.5 * 1.5) + 1.0 + std::sqrt(0.5 * 0.5 + 1.5 * 1.5)));
}

// Sides along neither axis: drawings five times as large and turned, with every corner on a whole number.
TEST_CASE("path: chooses the same way however the map is turned") {
    struct Way final {
        Drawing rows;
        Math::Vec3 start;
        Math::Vec3 goal;
        double shortest = 0.0;
    };
    const double diagonal = std::sqrt(1.5 * 1.5 + 1.5 * 1.5);
    const double beside = std::sqrt(0.5 * 0.5 + 1.5 * 1.5);
    const Way ways[] = {
        {{"0000", "00.0", "0000"}, {0.5F, 0, 2.5F}, {3.5F, 0, 0.5F}, diagonal + beside},
        {{"0000", "00.0", "0000"}, {3.5F, 0, 0.5F}, {0.5F, 0, 2.5F}, diagonal + beside},
        {{"0000", "00.0", "0..0"}, {0.5F, 0, 0.5F}, {3.5F, 0, 0.5F}, diagonal + 1.0 + beside},
        // Over the hole; under it is 0.46 longer.
        {{"0000", "00.0", "0..0", "0000"}, {3.5F, 0, 2.5F}, {0.5F, 0, 1.5F}, std::sqrt(0.5 * 0.5 + 0.5 * 0.5) + 1.0 + diagonal},
    };
    for (const Way& way : ways) {
        for (const auto& [cosine, sine] : {std::pair{3, 4}, {-4, 3}, {-3, -4}, {4, -3}}) {
            CAPTURE(cosine);
            const auto turned = [byX = cosine, byZ = sine](const auto& at) {
                auto to = at;
                to.x = at.x * byX - at.z * byZ + 7;
                to.z = at.x * byZ + at.z * byX + 11;
                return to;
            };
            Surface surface = Draw(way.rows);
            for (Math::Vec3i& vertex : surface.tile.vertices) vertex = turned(vertex);
            PathSearch search;
            const auto path = FindPath(Build(surface), search, turned(way.start), turned(way.goal), {0.001F, 0});
            REQUIRE(path.has_value());
            CHECK(path->length == doctest::Approx(5.0 * way.shortest));
        }
    }
}

TEST_CASE("path: chooses by the length sideways, whatever the height on the way") {
    Surface surface = Draw({"00000", "0...0", "0...0", "00000"});
    for (Math::Vec3i& vertex : surface.tile.vertices) {
        if (vertex.z <= 1 && (vertex.x == 2 || vertex.x == 3)) vertex.y = 5;
    }
    CHECK(Find(Build(surface), {0.5F, 0, 1.25F}, {4.5F, 0, 1.25F}) == "Goal 0.5,0,1.25 1,0,1 4,0,1 4.5,0,1.25");
}

TEST_CASE("path: a goal that cannot be reached ends at the nearest point that can, and says so") {
    const NavMesh mesh = Build(Draw({"000", "...", "0.0"}));
    CHECK(Find(mesh, {0.5F, 0, 0.5F}, {2.5F, 0, 0.25F}) == "NearestReachable 0.5,0,0.5 1,0,0.25");
    CHECK(Find(mesh, {2.5F, 0, 2.5F}, {0.5F, 0, 0.5F}) == "NearestReachable 2.5,0,2.5 0.5,0,2");
    // Of two points as near, the one found first: it stays where it is instead of going round to the other.
    CHECK(Find(Build(Draw({"0.0", "00."})), {1, 0, 2}, {2, 0, 2}) == "NearestReachable 1,0,2");
    // Which point is nearest goes by the floors: over the stairs' own height, 2.25 up, their end would be.
    Surface stairs = Stairs();
    const auto first = static_cast<std::uint32_t>(stairs.tile.vertices.size());
    for (const Math::Vec3i& at : {Math::Vec3i{3, 6, 2}, {4, 6, 2}, {4, 6, 3}, {3, 6, 3}}) stairs.tile.vertices.push_back(at);
    stairs.tile.polygons.push_back({first, first + 1, first + 2, first + 3});
    stairs.tile.floors.push_back(stairs.tile.polygons.back());
    stairs.tile.polygonFloors.push_back({4});
    CHECK(Find(Build(stairs), {0.5F, 0, 0.5F}, {3.25F, 6, 2.5F}) == "NearestReachable 0.5,0,0.5 3.25,3,1");
    // Squares that meet at a corner only are not neighbours.
    CHECK(Find(Build(Draw({".0", "0."})), {0.5F, 0, 0.5F}, {1.5F, 0, 1.5F}) == "NearestReachable 0.5,0,0.5 1,0,1");
}

TEST_CASE("path: the limit of polygons to look at ends it early, and says so") {
    const NavMesh mesh = Build(Draw({"00000"}));
    const auto limited = [&](const std::uint32_t limit) { return Find(mesh, {0.5F, 0, 0.5F}, {4.5F, 0, 0.5F}, {}, {.maxPolygons = limit}); };
    CHECK(limited(1) == "SearchLimit 0.5,0,0.5 1,0,0.5");
    CHECK(limited(3) == "SearchLimit 0.5,0,0.5 3,0,0.5");
    CHECK(limited(4) == "Goal 0.5,0,0.5 4.5,0,0.5");
    CHECK(limited(0) == "Goal 0.5,0,0.5 4.5,0,0.5");
    // Everything there is was looked at: not the limit's doing.
    CHECK(Find(Build(Draw({"0.0"})), {0.5F, 0, 0.5F}, {2.5F, 0, 0.5F}, {}, {.maxPolygons = 1}) == "NearestReachable 0.5,0,0.5 1,0,0.5");
}

TEST_CASE("path: says how many polygons it looked at") {
    PathSearch search;
    const auto lookedAt = [&](const Drawing& rows, const Math::Vec3 goal, const std::uint32_t limit) {
        const auto path = FindPath(Build(Draw(rows)), search, {0.5F, 0, 0.5F}, goal, {}, {.maxPolygons = limit});
        REQUIRE(path.has_value());
        return path->lookedAt;
    };
    CHECK(lookedAt({"00000"}, {0.75F, 0, 0.5F}, 0) == 0U);
    // Each before the goal's.
    CHECK(lookedAt({"00000"}, {4.5F, 0, 0.5F}, 0) == 4U);
    CHECK(lookedAt({"00000"}, {4.5F, 0, 0.5F}, 3) == 3U);
    // All that can be reached.
    CHECK(lookedAt({"00.0"}, {3.5F, 0, 0.5F}, 0) == 2U);
}

// The reach is asked for: what a body may be off the surface by, the Module does not guess.
template <class... Reach>
concept FindsPathGiven = requires(const NavMesh& mesh, PathSearch& search, Math::Vec3 point, Reach... reach) {
    FindPath(mesh, search, point, point, reach...);
};
static_assert(FindsPathGiven<SearchReach> && !FindsPathGiven<>);

TEST_CASE("path: starts and ends on the surface within reach, and a start or goal without one is an error") {
    const NavMesh mesh = Build(Draw({"00"}));
    const SearchReach reach{0.5F, 1.0F};
    CHECK(Find(mesh, {-0.5F, 1, 0.5F}, {2.5F, -1, 0.5F}, reach) == "Goal 0,0,0.5 2,0,0.5");
    CHECK(Find(mesh, {-0.6F, 0, 0.5F}, {1, 0, 0.5F}, reach) == "StartNotWalkable");
    CHECK(Find(mesh, {1, 1.1F, 0.5F}, {1, 0, 0.5F}, reach) == "StartNotWalkable");
    // Among the polygons and too far from each.
    CHECK(Find(Build(Draw({"0...0"})), {2.5F, 0, 0.5F}, {0.5F, 0, 0.5F}, reach) == "StartNotWalkable");
    CHECK(Find(mesh, {1, 0, 0.5F}, {2.6F, 0, 0.5F}, reach) == "GoalNotWalkable");
    CHECK(Find(mesh, {1, 0, 0.5F}, {1, -0.1F, 0.5F}) == "GoalNotWalkable");
    CHECK(Find(mesh, {kNan, 0, 0}, {1, 0, 0.5F}) == "InvalidQuery");
    CHECK(Find(mesh, {1, 0, 0.5F}, {1, 0, kInfinity}) == "InvalidQuery");
    CHECK(Find(mesh, {1, 0, 0.5F}, {1, 0, 0.5F}, {-1, 0}) == "InvalidQuery");
}

TEST_CASE("path: goes on from tile to tile, both ways") {
    const NavMesh mesh = Build(DrawTiles({"0000", "0000", "0000", "0000"}, 2));
    CHECK(Find(mesh, {0.5F, 0, 0.5F}, {3.5F, 0, 1.25F}) == "Goal 0.5,0,0.5 3.5,0,1.25");
    CHECK(Find(mesh, {3.5F, 0, 1.25F}, {0.5F, 0, 0.5F}) == "Goal 3.5,0,1.25 0.5,0,0.5");
    CHECK(Find(mesh, {0.5F, 0, 0.5F}, {1.25F, 0, 3.5F}) == "Goal 0.5,0,0.5 1.25,0,3.5");
    CHECK(Find(mesh, {1.25F, 0, 3.5F}, {0.5F, 0, 0.5F}) == "Goal 1.25,0,3.5 0.5,0,0.5");
    CHECK(Find(mesh, {0.5F, 0, 0.5F}, {3.5F, 0, 3.25F}) == "Goal 0.5,0,0.5 3.5,0,3.25");
    // Tiles beside each other without a seam are apart.
    TiledSurface apart = DrawTiles({"0000"}, 2);
    apart.tiles[0].seams.clear();
    CHECK(Find(Build(apart), {0.5F, 0, 0.5F}, {3.5F, 0, 0.5F}) == "NearestReachable 0.5,0,0.5 2,0,0.5");
}

// The corner (1, 1) is where the seam ends, between a floor at 0 and one at 1.
TEST_CASE("path: turns at the end of a seam on the higher of the floors there, both ways") {
    const NavMesh mesh = Build(DrawTiles({"0.", "01"}, 1));
    CHECK(Find(mesh, {0.5F, 0, 1.5F}, {2, 1, 0.75F}) == "Goal 0.5,0,1.5 1,1,1 2,1,0.75");
    CHECK(Find(mesh, {2, 1, 0.75F}, {0.5F, 0, 1.5F}) == "Goal 2,1,0.75 1,1,1 0.5,0,1.5");
    // The first two squares in one tile, where the side they share gives the corner a height of its own.
    const NavMesh beside = Build(DrawTiles({"00..", "001."}, 2));
    CHECK(Find(beside, {1.5F, 0, 1.5F}, {3, 1, 0.75F}) == "Goal 1.5,0,1.5 2,1,1 3,1,0.75");
    CHECK(Find(beside, {3, 1, 0.75F}, {1.5F, 0, 1.5F}) == "Goal 3,1,0.75 2,1,1 1.5,0,1.5");
}

// The way out sees a side at 0 there before the seams to 1: two tiles gave the corner (2, 2) different heights.
TEST_CASE("path: turns at one height where ways of several tiles meet, both ways") {
    const NavMesh mesh = Build(DrawTiles({"1100", "..00", "0000"}, 2));
    CHECK(Find(mesh, {0.5F, 0, 0.5F}, {0.5F, 1, 2.5F}) == "Goal 0.5,0,0.5 2,0,1 2,1,2 0.5,1,2.5");
    CHECK(Find(mesh, {0.5F, 1, 2.5F}, {0.5F, 0, 0.5F}) == "Goal 0.5,1,2.5 2,1,2 2,0,1 0.5,0,0.5");
}

// Random drawings: a path reaches the goal exactly when a flood fill does; every part of it is over floor; and one
// PathSearch used for all of them answers as a new one does. Every other drawing is in tiles.
TEST_CASE("path: on random drawings, reaches what is connected and never leaves the floor") {
    std::uint64_t state = 7;
    const auto next = [&state](const std::uint32_t bound) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<std::uint32_t>((state >> 33) % bound);
    };
    constexpr std::size_t kSide = 12;
    PathSearch kept;
    int reached = 0;
    int unreached = 0;
    for (int round = 0; round < 60; ++round) {
        Drawing rows(kSide, std::string(kSide, '.'));
        for (std::string& row : rows) {
            for (char& square : row) square = next(100) < 68 ? '0' : '.';
        }
        const auto floor = [&](const std::size_t x, const std::size_t z) { return rows[kSide - 1 - z][x] == '0'; };
        const NavMesh mesh = round % 2 == 0 ? Build(Draw(rows)) : Build(DrawTiles(rows, 5));
        for (int pair = 0; pair < 20; ++pair) {
            std::size_t cells[4]{};
            do {
                for (std::size_t& cell : cells) cell = next(kSide);
            } while (!floor(cells[0], cells[1]) || !floor(cells[2], cells[3]));
            const auto inside = [&](const std::size_t cell) { return static_cast<float>(cell) + 0.125F * static_cast<float>(1 + next(7)); };
            const Math::Vec3 start{inside(cells[0]), 0, inside(cells[1])};
            const Math::Vec3 goal{inside(cells[2]), 0, inside(cells[3])};

            std::vector<bool> flooded(kSide * kSide);
            std::vector<std::pair<std::size_t, std::size_t>> open{{cells[0], cells[1]}};
            flooded[cells[1] * kSide + cells[0]] = true;
            while (!open.empty()) {
                const auto [x, z] = open.back();
                open.pop_back();
                // Below 0 wraps to a large number, which is outside.
                for (const auto& [besideX, besideZ] : {std::pair{x + 1, z}, {x - 1, z}, {x, z + 1}, {x, z - 1}}) {
                    if (besideX >= kSide || besideZ >= kSide || !floor(besideX, besideZ) || flooded[besideZ * kSide + besideX]) continue;
                    flooded[besideZ * kSide + besideX] = true;
                    open.push_back({besideX, besideZ});
                }
            }

            const auto path = FindPath(mesh, kept, start, goal, {});
            REQUIRE(path.has_value());
            const bool connected = flooded[cells[3] * kSide + cells[2]];
            CHECK((path->end == PathEnd::Goal) == connected);
            ++(connected ? reached : unreached);
            CHECK(Text(*path) == Find(mesh, start, goal));
            for (std::size_t i = 0; i + 1 < path->points.size(); ++i) {
                for (int step = 0; step <= 200; ++step) {
                    const Math::Vec3 at = path->points[i] + (path->points[i + 1] - path->points[i]) * (static_cast<float>(step) / 200.0F);
                    CHECK(NearestPoint(mesh, at, {1e-5F, 0}).value().has_value());
                }
            }
        }
    }
    CHECK(reached > 100);
    CHECK(unreached > 100);
}
