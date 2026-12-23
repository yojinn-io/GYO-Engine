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
// side by side share their corners when they have the same height there.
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

std::string Find(const NavMesh& mesh, const Math::Vec3 start, const Math::Vec3 goal, const PathOptions& options = {}) {
    PathSearch search;
    const auto path = FindPath(mesh, search, start, goal, options);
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

TEST_CASE("nearest point: a sloping polygon answers with its height there") {
    Surface surface = Draw({"0"});
    for (Math::Vec3i& vertex : surface.tile.vertices) vertex.y = vertex.x * 2;
    const NavMesh mesh = Build(surface);
    CHECK(Nearest(mesh, {0.25F, 0, 0.75F}, {0, 1}) == "0.25,0.5,0.75");
    CHECK(Nearest(mesh, {0.75F, 0, 0.25F}, {0, 2}) == "0.75,1.5,0.25");
    CHECK(Nearest(mesh, {1.5F, 2, 0.25F}, {1, 0}) == "1,2,0.25");
}

TEST_CASE("nearest point: a side straight up is only a point from above") {
    Surface surface = Draw({"0"});
    surface.tile.polygons[0].insert(surface.tile.polygons[0].begin(), 4);
    surface.tile.vertices.push_back({0, 2, 0});
    CHECK(Nearest(Build(surface), {2, 0, 0.5F}, {1, 0}) == "1,0,0.5");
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

TEST_CASE("path: goes round a hole by the shorter side") {
    const NavMesh mesh = Build(Draw({"00000", "0...0", "0...0", "00000"}));
    CHECK(Find(mesh, {0.5F, 0, 1.25F}, {4.5F, 0, 1.25F}) == "Goal 0.5,0,1.25 1,0,1 4,0,1 4.5,0,1.25");
    CHECK(Find(mesh, {0.5F, 0, 2.75F}, {4.5F, 0, 2.75F}) == "Goal 0.5,0,2.75 1,0,3 4,0,3 4.5,0,2.75");
}

TEST_CASE("path: a goal that cannot be reached ends at the nearest point that can, and says so") {
    const NavMesh mesh = Build(Draw({"000", "...", "0.0"}));
    CHECK(Find(mesh, {0.5F, 0, 0.5F}, {2.5F, 0, 0.25F}) == "NearestReachable 0.5,0,0.5 1,0,0.25");
    CHECK(Find(mesh, {2.5F, 0, 2.5F}, {0.5F, 0, 0.5F}) == "NearestReachable 2.5,0,2.5 0.5,0,2");
    // Of two points as near, the one found first: it stays where it is instead of going round to the other.
    CHECK(Find(Build(Draw({"0.0", "00."})), {1, 0, 2}, {2, 0, 2}) == "NearestReachable 1,0,2");
    // Squares that meet at a corner only are not neighbours.
    CHECK(Find(Build(Draw({".0", "0."})), {0.5F, 0, 0.5F}, {1.5F, 0, 1.5F}) == "NearestReachable 0.5,0,0.5 1,0,1");
}

TEST_CASE("path: the limit of polygons to look at ends it early, and says so") {
    const NavMesh mesh = Build(Draw({"00000"}));
    const auto limited = [&](const std::uint32_t limit) { return Find(mesh, {0.5F, 0, 0.5F}, {4.5F, 0, 0.5F}, {{}, limit}); };
    CHECK(limited(1) == "SearchLimit 0.5,0,0.5 1,0,0.5");
    CHECK(limited(3) == "SearchLimit 0.5,0,0.5 3,0,0.5");
    CHECK(limited(4) == "Goal 0.5,0,0.5 4.5,0,0.5");
    CHECK(limited(0) == "Goal 0.5,0,0.5 4.5,0,0.5");
    // Everything there is was looked at: not the limit's doing.
    CHECK(Find(Build(Draw({"0.0"})), {0.5F, 0, 0.5F}, {2.5F, 0, 0.5F}, {{}, 1}) == "NearestReachable 0.5,0,0.5 1,0,0.5");
}

TEST_CASE("path: starts and ends on the surface within reach, and a start or goal without one is an error") {
    const NavMesh mesh = Build(Draw({"00"}));
    const PathOptions reach{{0.5F, 1.0F}, 0};
    CHECK(Find(mesh, {-0.5F, 1, 0.5F}, {2.5F, -1, 0.5F}, reach) == "Goal 0,0,0.5 2,0,0.5");
    CHECK(Find(mesh, {-0.6F, 0, 0.5F}, {1, 0, 0.5F}, reach) == "StartNotWalkable");
    CHECK(Find(mesh, {1, 1.1F, 0.5F}, {1, 0, 0.5F}, reach) == "StartNotWalkable");
    CHECK(Find(mesh, {1, 0, 0.5F}, {2.6F, 0, 0.5F}, reach) == "GoalNotWalkable");
    CHECK(Find(mesh, {1, 0, 0.5F}, {1, -0.1F, 0.5F}) == "GoalNotWalkable");
    CHECK(Find(mesh, {kNan, 0, 0}, {1, 0, 0.5F}) == "InvalidQuery");
    CHECK(Find(mesh, {1, 0, 0.5F}, {1, 0, kInfinity}) == "InvalidQuery");
    CHECK(Find(mesh, {1, 0, 0.5F}, {1, 0, 0.5F}, {{-1, 0}, 0}) == "InvalidQuery");
}

// Random drawings: a path reaches the goal exactly when a flood fill does; every part of it is over floor; and one
// PathSearch used for all of them answers as a new one does.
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
        const NavMesh mesh = Build(Draw(rows));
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
