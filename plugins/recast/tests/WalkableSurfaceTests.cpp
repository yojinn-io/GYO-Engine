#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "plugins/recast/WalkableSurface.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// The Recast Plugin's contract (navigation.zh-Hant.md): the polygons are the cells kept, on small worlds whose answer is
// counted by hand and on random ones, and the requests it refuses.

using namespace GYO::Plugins::Recast;
using GYO::Engine::Math::Vec3i;
using Column2 = GYO::Engine::Math::Vec2i;

namespace {

using Column = std::pair<std::int32_t, std::int32_t>;

struct Built final {
    WalkableSurface surface;
    // The floors of every cell asked about and kept.
    std::map<Column, std::set<std::int32_t>> kept;
};

Built Build(const std::vector<CellBox>& solids, const CellBox& volume, const WalkableBody& body,
            const std::function<bool(Vec3i)>& keeps = {}) {
    Built built;
    auto surface = BuildWalkableSurface({volume, solids, body, [&](const Vec3i cell) {
                                             if (keeps && !keeps(cell)) return false;
                                             built.kept[{cell.x, cell.z}].insert(cell.y);
                                             return true;
                                         }});
    REQUIRE_MESSAGE(surface.has_value(), (surface ? std::string() : GYO::Engine::Base::Describe(surface.error())));
    built.surface = std::move(*surface);
    return built;
}

std::vector<Vec3i> Corners(const WalkableSurface& surface, const std::size_t polygon) {
    std::vector<Vec3i> corners;
    for (const std::uint32_t vertex : surface.polygons[polygon]) corners.push_back(surface.vertices.at(vertex));
    return corners;
}

std::int64_t Turn(const Vec3i a, const Vec3i b, const Vec3i c) {
    return std::int64_t{b.x - a.x} * (c.z - a.z) - std::int64_t{b.z - a.z} * (c.x - a.x);
}

std::int64_t DoubleArea(const WalkableSurface& surface) {
    std::int64_t area = 0;
    for (std::size_t p = 0; p < surface.polygons.size(); ++p) {
        const auto corners = Corners(surface, p);
        for (std::size_t i = 1; i + 1 < corners.size(); ++i) area += Turn(corners[0], corners[i], corners[i + 1]);
    }
    return area;
}

// Whether a convex counter-clockwise polygon and the inside of a cell overlap: no side of either parts them.
bool Overlaps(const std::vector<Vec3i>& corners, const Column cell) {
    const std::array<Vec3i, 4> square{Vec3i{cell.first, 0, cell.second}, Vec3i{cell.first + 1, 0, cell.second},
                                      Vec3i{cell.first + 1, 0, cell.second + 1}, Vec3i{cell.first, 0, cell.second + 1}};
    const auto parted = [](const auto& sides, const auto& others) {
        for (std::size_t i = 0; i < sides.size(); ++i) {
            const Vec3i a = sides[i];
            const Vec3i b = sides[(i + 1) % sides.size()];
            if (std::all_of(others.begin(), others.end(), [&](const Vec3i c) { return Turn(a, b, c) <= 0; })) return true;
        }
        return false;
    };
    return !parted(corners, square) && !parted(square, corners);
}

// Kept cells with a kept one beside them, within a step.
std::int64_t ConnectedCells(const Built& built, const std::int32_t maxStep) {
    std::int64_t cells = 0;
    for (const auto& [column, floors] : built.kept) {
        for (const std::int32_t floor : floors) {
            bool connected = false;
            for (const Column& offset : {Column{1, 0}, Column{-1, 0}, Column{0, 1}, Column{0, -1}}) {
                const auto beside = built.kept.find({column.first + offset.first, column.second + offset.second});
                if (beside == built.kept.end()) continue;
                for (const std::int32_t other : beside->second) connected = connected || std::abs(other - floor) <= maxStep;
            }
            if (connected) ++cells;
        }
    }
    return cells;
}

// No polygon over a cell that was not kept, each convex, a side in one direction once.
void CheckPolygons(const Built& built) {
    std::set<std::pair<std::uint32_t, std::uint32_t>> sides;
    for (std::size_t p = 0; p < built.surface.polygons.size(); ++p) {
        const auto& polygon = built.surface.polygons[p];
        const auto corners = Corners(built.surface, p);
        Vec3i low = corners[0];
        Vec3i high = corners[0];
        for (std::size_t i = 0; i < corners.size(); ++i) {
            const std::size_t next = (i + 1) % corners.size();
            CHECK(sides.emplace(polygon[i], polygon[next]).second);
            CHECK(std::all_of(corners.begin(), corners.end(), [&](const Vec3i c) { return Turn(corners[i], corners[next], c) >= 0; }));
            low = {std::min(low.x, corners[i].x), 0, std::min(low.z, corners[i].z)};
            high = {std::max(high.x, corners[i].x), 0, std::max(high.z, corners[i].z)};
        }
        for (std::int32_t z = low.z; z < high.z; ++z) {
            for (std::int32_t x = low.x; x < high.x; ++x) {
                if (!built.kept.contains({x, z})) CHECK_FALSE(Overlaps(corners, {x, z}));
            }
        }
    }
}

// The cells it gives are those that were kept, each region's its polygons' area, and of the regions without a polygon each is
// one cell.
void CheckRegions(const Built& built) {
    std::map<Column, std::set<std::int32_t>> given;
    std::map<std::uint32_t, std::int64_t> cells;
    std::set<std::pair<std::uint32_t, Column>> columns;
    for (const WalkableCell& cell : built.surface.cells) {
        CHECK(given[{cell.at.x, cell.at.z}].insert(cell.at.y).second);
        CHECK(columns.insert({cell.region, {cell.at.x, cell.at.z}}).second);
        ++cells[cell.region];
    }
    CHECK(given == built.kept);
    REQUIRE(built.surface.regions.size() == built.surface.polygons.size());
    std::map<std::uint32_t, std::int64_t> doubled;
    for (std::size_t p = 0; p < built.surface.polygons.size(); ++p) {
        const auto corners = Corners(built.surface, p);
        for (std::size_t i = 1; i + 1 < corners.size(); ++i) doubled[built.surface.regions[p]] += Turn(corners[0], corners[i], corners[i + 1]);
    }
    for (const auto& [region, count] : cells) CHECK((doubled.contains(region) ? doubled[region] == 2 * count : count == 1));
    for (const auto& [region, area] : doubled) CHECK(cells.contains(region));
}

// And the same area.
void CheckExact(const Built& built, const std::int32_t maxStep) {
    CHECK(DoubleArea(built.surface) == 2 * ConnectedCells(built, maxStep));
    CheckPolygons(built);
    CheckRegions(built);
}

using Cell = std::pair<Column, std::int32_t>;
constexpr std::array<Column, 4> kBeside{Column{1, 0}, Column{-1, 0}, Column{0, 1}, Column{0, -1}};

Column Next(const Column at, const Column way) { return {at.first + way.first, at.second + way.second}; }

// Whether the body can go from one cell to one beside it: a step at most, with room for it over both.
bool Connected(const std::vector<CellBox>& solids, const WalkableBody& body, const Cell& a, const Cell& b) {
    const auto ceiling = [&solids](const Cell& cell) {
        std::int32_t lowest = kMaxSurfaceHeight;
        for (const CellBox& solid : solids) {
            const auto [x, z] = cell.first;
            const bool over = solid.minimum.x <= x && x < solid.maximum.x && solid.minimum.z <= z && z < solid.maximum.z;
            if (over && solid.minimum.y >= cell.second) lowest = std::min(lowest, solid.minimum.y);
        }
        return lowest;
    };
    return std::abs(a.second - b.second) <= body.maxStep &&
           std::min(ceiling(a), ceiling(b)) - std::max(a.second, b.second) >= body.height;
}

// How many parts of more than one cell the kept cells make, going from cell to cell.
std::size_t CellParts(const Built& built, const std::vector<CellBox>& solids, const WalkableBody& body) {
    std::set<Cell> left;
    for (const auto& [column, floors] : built.kept) {
        for (const std::int32_t floor : floors) left.insert({column, floor});
    }
    std::size_t parts = 0;
    while (!left.empty()) {
        std::vector<Cell> found{*left.begin()};
        left.erase(left.begin());
        for (std::size_t i = 0; i < found.size(); ++i) {
            const Cell cell = found[i];
            for (const Column& way : kBeside) {
                for (std::int32_t other = cell.second - body.maxStep; other <= cell.second + body.maxStep; ++other) {
                    const Cell beside{Next(cell.first, way), other};
                    if (!left.contains(beside) || !Connected(solids, body, cell, beside)) continue;
                    left.erase(beside);
                    found.push_back(beside);
                }
            }
        }
        if (found.size() > 1) ++parts;
    }
    return parts;
}

// Pairs of connected cells, both under polygons, between which a polygon ends and none goes on.
std::size_t PartedCells(const Built& built, const std::vector<CellBox>& solids, const WalkableBody& body) {
    const WalkableSurface& surface = built.surface;
    std::set<std::pair<std::uint32_t, std::uint32_t>> sides;
    for (const auto& polygon : surface.polygons) {
        for (std::size_t i = 0; i < polygon.size(); ++i) sides.insert({polygon[i], polygon[(i + 1) % polygon.size()]});
    }
    // By region: the cell a polygon ends at, and the one across.
    std::set<std::tuple<std::uint32_t, Column, Column>> ends;
    for (std::size_t p = 0; p < surface.polygons.size(); ++p) {
        const auto& polygon = surface.polygons[p];
        for (std::size_t i = 0; i < polygon.size(); ++i) {
            const std::uint32_t next = polygon[(i + 1) % polygon.size()];
            if (sides.contains({next, polygon[i]})) continue;
            const Vec3i from = surface.vertices[polygon[i]];
            const Vec3i to = surface.vertices[next];
            CHECK((from.x == to.x || from.z == to.z));
            for (std::int32_t x = std::min(from.x, to.x); from.z == to.z && x < std::max(from.x, to.x); ++x) {
                const Column above{x, from.z};
                const Column below{x, from.z - 1};
                ends.insert(to.x > from.x ? std::tuple{surface.regions[p], above, below} : std::tuple{surface.regions[p], below, above});
            }
            for (std::int32_t z = std::min(from.z, to.z); from.x == to.x && z < std::max(from.z, to.z); ++z) {
                const Column right{from.x, z};
                const Column left{from.x - 1, z};
                ends.insert(to.z > from.z ? std::tuple{surface.regions[p], left, right} : std::tuple{surface.regions[p], right, left});
            }
        }
    }
    const std::set<std::uint32_t> withPolygon(surface.regions.begin(), surface.regions.end());
    std::map<Column, std::vector<WalkableCell>> cells;
    for (const WalkableCell& cell : surface.cells) cells[{cell.at.x, cell.at.z}].push_back(cell);
    std::size_t parted = 0;
    for (const WalkableCell& cell : surface.cells) {
        const Column at{cell.at.x, cell.at.z};
        for (const Column& way : kBeside) {
            if (!ends.contains({cell.region, at, Next(at, way)})) continue;
            for (const WalkableCell& other : cells[Next(at, way)]) {
                if (withPolygon.contains(other.region) && Connected(solids, body, {at, cell.at.y}, {Next(at, way), other.at.y})) ++parted;
            }
        }
    }
    return parted;
}

// And how many the polygons make, going over the sides they share.
std::size_t PolygonParts(const WalkableSurface& surface) {
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::size_t> sides;
    const auto next = [](const auto& polygon, const std::size_t i) { return polygon[(i + 1) % polygon.size()]; };
    for (std::size_t p = 0; p < surface.polygons.size(); ++p) {
        for (std::size_t i = 0; i < surface.polygons[p].size(); ++i) sides[{surface.polygons[p][i], next(surface.polygons[p], i)}] = p;
    }
    std::set<std::size_t> left;
    for (std::size_t p = 0; p < surface.polygons.size(); ++p) left.insert(p);
    std::size_t parts = 0;
    for (; !left.empty(); ++parts) {
        std::vector<std::size_t> found{*left.begin()};
        left.erase(left.begin());
        for (std::size_t f = 0; f < found.size(); ++f) {
            const auto polygon = surface.polygons[found[f]];
            for (std::size_t i = 0; i < polygon.size(); ++i) {
                const auto beside = sides.find({next(polygon, i), polygon[i]});
                if (beside != sides.end() && left.erase(beside->second) == 1) found.push_back(beside->second);
            }
        }
    }
    return parts;
}

// A floor of side cells with its top at 0, and room above.
CellBox Floor(const std::int32_t side) { return {{0, -16, 0}, {side, 0, side}}; }
CellBox Volume(const std::int32_t side) { return {{0, -16, 0}, {side, 64, side}}; }

constexpr WalkableBody kBody{2, 20, 8};

struct Random final {
    std::uint64_t state;
    std::int32_t Next(const std::uint32_t bound) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<std::int32_t>((state >> 33) % bound);
    }
};

} // namespace

TEST_CASE("surface: a floor loses the body's radius on every side") {
    const Built built = Build({Floor(20)}, Volume(20), kBody);
    CHECK(DoubleArea(built.surface) == 2 * 16 * 16);
    CHECK_FALSE(built.surface.watershedRefused.has_value());
    for (const Vec3i vertex : built.surface.vertices) CHECK(vertex.y == 0);
    CheckExact(built, kBody.maxStep);
}

TEST_CASE("surface: a wall is a hole, a step is not, a drop is") {
    SUBCASE("a wall") {
        const Built built = Build({Floor(20), {{8, 0, 8}, {12, 30, 12}}}, Volume(20), kBody);
        // The radius in half cells counts diagonals as three, so the hole's corners are cut.
        CHECK(DoubleArea(built.surface) < 2 * (16 * 16 - 4 * 4 - 4 * 4 * 2));
        CHECK_FALSE(built.kept.contains({9, 9}));
        CheckExact(built, kBody.maxStep);
    }
    SUBCASE("a step") {
        const Built built = Build({Floor(20), {{10, 0, 0}, {20, 8, 20}}}, Volume(20), kBody);
        CHECK(DoubleArea(built.surface) == 2 * 16 * 16);
        CHECK(built.kept.at({9, 9}) == std::set<std::int32_t>{0});
        CHECK(built.kept.at({10, 9}) == std::set<std::int32_t>{8});
        CheckExact(built, kBody.maxStep);
    }
    SUBCASE("one more than a step") {
        const Built built = Build({Floor(20), {{10, 0, 0}, {20, 9, 20}}}, Volume(20), kBody);
        CHECK(DoubleArea(built.surface) == 2 * 2 * 6 * 16);
        CheckExact(built, kBody.maxStep);
    }
}

TEST_CASE("surface: a ceiling lower than the body leaves nothing under it, one as high as the body does") {
    const auto under = [](const std::int32_t ceiling) {
        return Build({Floor(20), {{0, ceiling, 0}, {20, ceiling + 4, 20}}}, Volume(20), kBody);
    };
    CHECK_FALSE(under(19).kept.at({9, 9}).contains(0));
    CHECK(under(20).kept.at({9, 9}).contains(0));
}

TEST_CASE("surface: a cell the caller refuses is left out, and coordinates are the caller's") {
    const CellBox volume{{-50, -4, 30}, {-30, 60, 50}};
    const Built built = Build({{{-50, -4, 30}, {-30, 0, 50}}}, volume, kBody, [](const Vec3i cell) { return cell.x < -40; });
    CHECK(DoubleArea(built.surface) == 2 * 8 * 16);
    for (const Vec3i vertex : built.surface.vertices) {
        CHECK(vertex.x >= -48);
        CHECK(vertex.x <= -40);
        CHECK(vertex.z >= 32);
        CHECK(vertex.z <= 48);
    }
    CheckExact(built, kBody.maxStep);
}

// Recast fills a hole of one cell when a region goes round it, as its usual ones do (WalkableSurface.cpp).
TEST_CASE("surface: a single refused cell stays out") {
    const Built built = Build({Floor(20)}, Volume(20), kBody, [](const Vec3i cell) { return cell.x != 9 || cell.z != 9; });
    CHECK(DoubleArea(built.surface) == 2 * (16 * 16 - 1));
    REQUIRE(built.surface.watershedRefused.has_value());
    CHECK(built.surface.watershedRefused->code == RecastErrorCode::BuildFailed);
    REQUIRE(built.surface.watershedRefused->where.has_value());
    CHECK(built.surface.watershedRefused->where->minimum == Vec3i{9, 0, 9});
    CHECK(built.surface.watershedRefused->where->maximum == Vec3i{10, 1, 10});
    CheckExact(built, kBody.maxStep);
}

// The corner is out as well, but no polygon is over it.
TEST_CASE("surface: the place it names is the cell that was filled, not the first that is out") {
    const Built built = Build({Floor(20)}, Volume(20), kBody, [](const Vec3i cell) {
        return !(cell.x == 9 && cell.z == 9) && !(cell.x < 5 && cell.z < 5) && !(cell.x > 14 && cell.z < 5);
    });
    REQUIRE(built.surface.watershedRefused.has_value());
    REQUIRE(built.surface.watershedRefused->where.has_value());
    CHECK(built.surface.watershedRefused->where->minimum == Vec3i{9, 0, 9});
    CheckExact(built, kBody.maxStep);
}

// Recast makes room for eight outlines and warns when it needs more, which is no fault.
TEST_CASE("surface: a floor with many holes is cut the usual way") {
    const Built built = Build({Floor(40)}, Volume(40), kBody, [](const Vec3i cell) {
        return cell.x < 6 || cell.x >= 34 || cell.z < 6 || cell.z >= 34 || cell.x % 8 < 6 || cell.z % 8 < 6;
    });
    CHECK_FALSE(built.surface.watershedRefused.has_value());
    CHECK(DoubleArea(built.surface) == 2 * (36 * 36 - 16 * 4));
    CheckExact(built, kBody.maxStep);
}

TEST_CASE("surface: nowhere to stand is an empty surface") {
    CHECK(Build({}, Volume(20), kBody).surface.polygons.empty());
    CHECK(Build({Floor(4)}, Volume(20), kBody).surface.polygons.empty());
    CHECK(Build({Floor(20)}, Volume(20), kBody, [](Vec3i) { return false; }).surface.polygons.empty());
}

// Where no cell has one on all four sides, Recast's usual regions are none at all, which it does not call a failure.
TEST_CASE("surface: a floor narrow all over is a surface too") {
    const auto narrow = [](const std::int32_t side, const std::int32_t radius) {
        const Built built = Build({Floor(side)}, Volume(side), {radius, 20, 8});
        CHECK(DoubleArea(built.surface) == 2 * 2 * 2);
        CHECK(built.surface.watershedRefused.has_value());
        CheckExact(built, 8);
    };
    narrow(2, 0);
    narrow(4, 1);
}

// Worlds of boxes at every height. The listed seeds are ones where Recast's own outline between two regions, a straight
// line, cuts across cells that are not walkable (WalkableSurface.cpp, DistinguishNeighbours); about one in four hundred.
TEST_CASE("surface: the polygons are exactly the cells kept, on random worlds") {
    std::vector<std::uint64_t> seeds{910, 1004, 1386, 1639, 3261, 3385, 3666, 3894, 3900};
    for (std::uint64_t seed = 0; seed < 300; ++seed) seeds.push_back(seed);
    for (const std::uint64_t seed : seeds) {
        CAPTURE(seed);
        Random random{seed * 77 + 5};
        const std::int32_t side = 40 + random.Next(60);
        std::vector<CellBox> solids{Floor(side)};
        const std::int32_t boxes = 2 + random.Next(30);
        const auto cells = static_cast<std::uint32_t>(side / 4);
        for (std::int32_t i = 0; i < boxes; ++i) {
            const std::int32_t x = 4 * random.Next(cells);
            const std::int32_t z = 4 * random.Next(cells);
            const std::int32_t y = 4 * random.Next(5);
            const std::int32_t width = 4 * (1 + random.Next(5));
            const std::int32_t depth = 4 * (1 + random.Next(5));
            const std::int32_t height = 4 * (1 + random.Next(4));
            solids.push_back({{x, y, z}, {std::min(side, x + width), y + height, std::min(side, z + depth)}});
        }
        const WalkableBody body{1 + random.Next(3), 20, 8};
        const Built built = Build(solids, Volume(side), body);
        // Cut across cells, a world is refused and cut the second way: right still, but with longer paths.
        CHECK_FALSE(built.surface.watershedRefused.has_value());
        CheckExact(built, body.maxStep);
    }
}

// What the worlds below have to contain to say anything: each is a shape some step of the bake can get wrong.
struct Shapes final {
    // A cell not kept, all eight round it kept.
    int loneHoles = 0;
    // Two kept cells that meet in a corner only.
    int corners = 0;
    // A floor with a solid over it, lower than the body.
    int lowCeilings = 0;
    // A kept cell with none on two opposite sides and one on both others.
    int narrows = 0;
};

void Count(Shapes& shapes, const Built& built, const std::vector<CellBox>& solids, const WalkableBody& body, const std::int32_t side) {
    const auto kept = [&](const std::int32_t x, const std::int32_t z) { return built.kept.contains({x, z}) ? 1 : 0; };
    for (std::int32_t z = 1; z + 1 < side; ++z) {
        for (std::int32_t x = 1; x + 1 < side; ++x) {
            const int across = kept(x - 1, z) + kept(x + 1, z);
            const int along = kept(x, z - 1) + kept(x, z + 1);
            const int diagonal = kept(x - 1, z - 1) + kept(x + 1, z - 1) + kept(x - 1, z + 1) + kept(x + 1, z + 1);
            if (kept(x, z) == 0 && across + along + diagonal == 8) ++shapes.loneHoles;
            if (kept(x, z) == 1 && ((across == 0 && along == 2) || (across == 2 && along == 0))) ++shapes.narrows;
            if (kept(x, z) + kept(x + 1, z + 1) == 2 && kept(x + 1, z) + kept(x, z + 1) == 0) ++shapes.corners;
            if (kept(x, z) + kept(x + 1, z + 1) == 0 && kept(x + 1, z) + kept(x, z + 1) == 2) ++shapes.corners;
        }
    }
    for (const CellBox& floor : solids) {
        for (const CellBox& over : solids) {
            const std::int32_t room = over.minimum.y - floor.maximum.y;
            if (room > 0 && room < body.height && over.minimum.x < floor.maximum.x && floor.minimum.x < over.maximum.x &&
                over.minimum.z < floor.maximum.z && floor.minimum.z < over.maximum.z) {
                ++shapes.lowCeilings;
            }
        }
    }
}

// Cells without a polygon, which is no way on, beside connected cells of two regions or more.
std::size_t LoneBetween(const Built& built, const std::vector<CellBox>& solids, const WalkableBody& body) {
    const std::set<std::uint32_t> withPolygon(built.surface.regions.begin(), built.surface.regions.end());
    std::size_t between = 0;
    for (const WalkableCell& cell : built.surface.cells) {
        if (withPolygon.contains(cell.region)) continue;
        std::set<std::uint32_t> beside;
        for (const WalkableCell& other : built.surface.cells) {
            if (std::abs(other.at.x - cell.at.x) + std::abs(other.at.z - cell.at.z) != 1) continue;
            if (Connected(solids, body, {{cell.at.x, cell.at.z}, cell.at.y}, {{other.at.x, other.at.z}, other.at.y})) beside.insert(other.region);
        }
        if (beside.size() > 1) ++between;
    }
    return between;
}

// The place of a refusal: a box with a cell of the volume in it. Around a corner it reaches a cell past the volume's edge.
void CheckPlace(const RecastError& error, const CellBox& volume) {
    REQUIRE(error.where.has_value());
    const auto& [low, high] = *error.where;
    CHECK((low.x < high.x && low.x < volume.maximum.x && volume.minimum.x < high.x));
    CHECK((low.y < high.y && low.y < volume.maximum.y && volume.minimum.y < high.y));
    CHECK((low.z < high.z && low.z < volume.maximum.z && volume.minimum.z < high.z));
}

bool NoSideInCommon(const RecastError& error) { return error.message == "connected cells have no side in common"; }

// Boxes of any size and cells refused one by one: far finer than a map. Recast cannot cut every one of these
// into polygons, either way; then it has to say so and where, never give a surface that is not the cells.
TEST_CASE("surface: on worlds as fine as a cell it is the cells kept, or refused with the place") {
    Shapes shapes;
    constexpr int kWorlds = 600;
    int refused = 0;
    // Of the refused: cut right, but not so that a path can go straight on everywhere.
    int parted = 0;
    int secondWay = 0;
    std::int64_t cells = 0;
    std::int64_t lost = 0;
    for (std::uint64_t seed = 0; seed < kWorlds; ++seed) {
        CAPTURE(seed);
        Random random{seed * 91 + 17};
        const std::int32_t side = 10 + random.Next(40);
        std::vector<CellBox> solids{Floor(side)};
        const std::int32_t boxes = 2 + random.Next(40);
        for (std::int32_t i = 0; i < boxes; ++i) {
            const std::int32_t x = random.Next(static_cast<std::uint32_t>(side));
            const std::int32_t z = random.Next(static_cast<std::uint32_t>(side));
            const std::int32_t y = 4 * random.Next(7);
            const std::int32_t width = 1 + random.Next(12);
            const std::int32_t height = 4 * (1 + random.Next(4));
            const std::int32_t depth = 1 + random.Next(12);
            solids.push_back({{x, y, z}, {std::min(side, x + width), y + height, std::min(side, z + depth)}});
        }
        const WalkableBody body{random.Next(3), 20, 8};
        std::set<Column> gone;
        for (std::int32_t i = random.Next(60); i > 0; --i) {
            const std::int32_t x = random.Next(static_cast<std::uint32_t>(side));
            gone.insert({x, random.Next(static_cast<std::uint32_t>(side))});
        }
        Built built;
        const auto surface = BuildWalkableSurface({Volume(side), solids, body, [&](const Vec3i cell) {
                                                       if (gone.contains({cell.x, cell.z})) return false;
                                                       built.kept[{cell.x, cell.z}].insert(cell.y);
                                                       return true;
                                                   }});
        if (!surface) {
            ++refused;
            if (NoSideInCommon(surface.error())) {
                ++parted;
                // Kept a cell or more from every edge, no floors meet so that this happens.
                CHECK(body.radius == 0);
            }
            CHECK(surface.error().code == RecastErrorCode::BuildFailed);
            CheckPlace(surface.error(), Volume(side));
            continue;
        }
        built.surface = *surface;
        if (surface->watershedRefused) ++secondWay;
        if (surface->watershedRefused && NoSideInCommon(*surface->watershedRefused)) CHECK(body.radius == 0);
        CheckPolygons(built);
        CheckRegions(built);
        const std::int64_t missing = 2 * ConnectedCells(built, body.maxStep) - DoubleArea(built.surface);
        CHECK(missing >= 0);
        if (missing == 0) CHECK(PolygonParts(built.surface) == CellParts(built, solids, body));
        CHECK(PartedCells(built, solids, body) == 0);
        CHECK(LoneBetween(built, solids, body) == 0);
        cells += ConnectedCells(built, body.maxStep);
        lost += missing / 2;
        Count(shapes, built, solids, body, side);
    }
    MESSAGE("refused " << refused << " of " << kWorlds << " (" << parted << " without a side in common), cut the second way " << secondWay << ", lost " << lost << " of " << cells << " cells; lone holes " << shapes.loneHoles
                       << ", corners " << shapes.corners << ", low ceilings " << shapes.lowCeilings << ", narrows " << shapes.narrows);
    // Each of the three ends is met: as usual, the second way, refused.
    CHECK(refused > 0);
    CHECK(secondWay > kWorlds / 10);
    CHECK(refused + secondWay < kWorlds);
    CHECK(refused - parted <= kWorlds / 50);
    CHECK(parted <= kWorlds / 20);
    CHECK(lost <= cells / 10000);
    CHECK(shapes.loneHoles > kWorlds);
    CHECK(shapes.corners > kWorlds);
    CHECK(shapes.lowCeilings > kWorlds);
    CHECK(shapes.narrows > kWorlds);
}

// A body with little room over its steps and no radius: its regions can meet at heights so far apart that Recast gives them no
// corner in common, though a body can go from one to the other. Such a world is cut the second way or refused.
TEST_CASE("surface: two connected cells always have a side in common") {
    int parted = 0;
    int given = 0;
    for (std::uint64_t seed = 0; seed < 300; ++seed) {
        CAPTURE(seed);
        Random random{seed * 131 + 7};
        const std::int32_t side = 6 + random.Next(9);
        std::vector<CellBox> solids{{{0, 0, 0}, {side, 1, side}}};
        for (std::int32_t i = 3 + random.Next(12); i > 0; --i) {
            const std::int32_t x = random.Next(static_cast<std::uint32_t>(side));
            const std::int32_t z = random.Next(static_cast<std::uint32_t>(side));
            const std::int32_t y = random.Next(7);
            const std::int32_t width = 1 + random.Next(5);
            const std::int32_t height = 1 + random.Next(3);
            const std::int32_t depth = 1 + random.Next(5);
            solids.push_back({{x, y, z}, {std::min(side, x + width), y + height, std::min(side, z + depth)}});
        }
        const WalkableBody body{0, 4, 3};
        const auto surface = BuildWalkableSurface({{{0, 0, 0}, {side, 20, side}}, solids, body, {}});
        if (!surface) {
            CheckPlace(surface.error(), {{0, 0, 0}, {side, 20, side}});
            if (NoSideInCommon(surface.error())) ++parted;
            continue;
        }
        ++given;
        if (surface->watershedRefused && NoSideInCommon(*surface->watershedRefused)) ++parted;
        CHECK(PartedCells({*surface, {}}, solids, body) == 0);
        CHECK(LoneBetween({*surface, {}}, solids, body) == 0);
    }
    MESSAGE("no side in common in " << parted << " of 300, " << given << " given as a surface");
    CHECK(parted > 10);
    CHECK(given > 100);
}

TEST_CASE("surface: a cell of another's column is not in it, only where it goes on") {
    const auto left = [](const std::vector<CellBox>& solids, const WalkableBody& body = kBody) {
        const auto surface = BuildWalkableSurface({Volume(20), solids, body, {}, [](const Column2 at) { return at.x < 10; }});
        REQUIRE(surface.has_value());
        return *surface;
    };
    const WalkableSurface flat = left({Floor(20)});
    CHECK(DoubleArea(flat) == 2 * 8 * 16);
    REQUIRE(flat.exits.size() == 16);
    CHECK(flat.exits.front().from == Vec3i{9, 0, 2});
    CHECK(flat.exits.front().to == Vec3i{10, 0, 2});
    CHECK(left({Floor(20), {{10, 0, 0}, {20, 8, 20}}}).exits.front().to == Vec3i{10, 8, 2});
    CHECK(left({Floor(20), {{10, 0, 0}, {20, 9, 20}}}).exits.empty());
    // A ceiling on this side, with the body's 20 over the step beside it or one less.
    const auto under = [&](const std::int32_t ceiling) {
        return left({Floor(20), {{10, 0, 0}, {20, 8, 20}}, {{0, ceiling, 0}, {10, ceiling + 4, 20}}}, {0, 20, 8}).exits.size();
    };
    CHECK(under(28) == 20);
    CHECK(under(27) == 0);
}

// Whose a column is, is asked in the caller's coordinates, wherever the volume lies.
TEST_CASE("surface: the columns are the volume's own") {
    const Vec3i by{-30, 0, 50};
    const auto surface = BuildWalkableSurface({{by, Vec3i{20, 100, 20} + by}, std::vector<CellBox>{{by, by + Vec3i{20, 1, 20}}}, kBody, {},
                                               [](const Column2 at) { return at.x < -20 && at.y < 60; }});
    REQUIRE(surface.has_value());
    CHECK(DoubleArea(*surface) == 2 * 8 * 8);
    CHECK(surface->exits.size() == 16);
}

// By itself a cell has no polygon, but this one is cut off from the cells beside it only by whose they are.
TEST_CASE("surface: a single cell that goes on into another's has a polygon") {
    const auto surface = BuildWalkableSurface({Volume(20), std::vector<CellBox>{Floor(20)}, kBody, {}, [](const Column2 at) { return at == Column2{9, 9}; }});
    REQUIRE(surface.has_value());
    CHECK(surface->exits.size() == 4);
    REQUIRE(surface->polygons.size() == 1);
    CHECK(Corners(*surface, 0) == std::vector<Vec3i>{{9, 0, 9}, {10, 0, 9}, {10, 0, 10}, {9, 0, 10}});
    CHECK(surface->regions == std::vector<std::uint32_t>{surface->cells.front().region});
}

// Each world whole and in two halves: together the halves are the same cells, and where they go on into each other is
// where two cells are connected, said by both alike. Every such cell has a polygon to go on from.
TEST_CASE("surface: two halves are the whole, and go on into each other where cells are connected") {
    using Exit = std::pair<Cell, Cell>;
    int halved = 0;
    int refused = 0;
    std::size_t over = 0;
    std::size_t single = 0;
    for (std::uint64_t seed = 0; seed < 300; ++seed) {
        CAPTURE(seed);
        Random random{seed * 57 + 3};
        const std::int32_t side = 10 + random.Next(20);
        const std::int32_t line = side / 2;
        std::vector<CellBox> solids{Floor(side)};
        for (std::int32_t i = 4 + random.Next(20); i > 0; --i) {
            const std::int32_t x = random.Next(static_cast<std::uint32_t>(side));
            const std::int32_t z = random.Next(static_cast<std::uint32_t>(side));
            const std::int32_t y = 4 * random.Next(7);
            const std::int32_t width = 1 + random.Next(8);
            const std::int32_t height = 4 * (1 + random.Next(4));
            const std::int32_t depth = 1 + random.Next(8);
            solids.push_back({{x, y, z}, {std::min(side, x + width), y + height, std::min(side, z + depth)}});
        }
        const WalkableBody body{random.Next(3), 20, 8};
        std::map<Column, std::set<std::int32_t>> all;
        const auto keeps = [&all](const Vec3i cell) {
            all[{cell.x, cell.z}].insert(cell.y);
            return true;
        };
        std::map<Column, std::set<std::int32_t>> given;
        std::array<std::set<Exit>, 2> exits;
        bool both = true;
        for (std::size_t half = 0; half < 2; ++half) {
            const auto surface = BuildWalkableSurface({Volume(side), solids, body, keeps, [&](const Column2 at) { return (at.x < line) == (half == 0); }});
            if (!surface) {
                both = false;
                CHECK(surface.error().where.has_value());
                continue;
            }
            std::map<std::uint32_t, std::int64_t> doubled;
            for (std::size_t p = 0; p < surface->polygons.size(); ++p) {
                const auto corners = Corners(*surface, p);
                for (std::size_t i = 1; i + 1 < corners.size(); ++i) doubled[surface->regions[p]] += Turn(corners[0], corners[i], corners[i + 1]);
            }
            std::map<std::uint32_t, std::int64_t> cells;
            for (const WalkableCell& cell : surface->cells) {
                given[{cell.at.x, cell.at.z}].insert(cell.at.y);
                ++cells[cell.region];
            }
            for (const WalkableExit& exit : surface->exits) {
                CHECK(doubled[exit.region] == 2 * cells[exit.region]);
                if (cells[exit.region] == 1) ++single;
                const Cell from{{exit.from.x, exit.from.z}, exit.from.y};
                const Cell to{{exit.to.x, exit.to.z}, exit.to.y};
                exits[half].insert(half == 0 ? Exit{from, to} : Exit{to, from});
            }
        }
        if (!both) {
            ++refused;
            continue;
        }
        ++halved;
        CHECK(given == all);
        CHECK(exits[0] == exits[1]);
        std::set<Exit> connected;
        for (const auto& [column, floors] : all) {
            if (column.first != line - 1) continue;
            for (const std::int32_t floor : floors) {
                const auto beside = all.find({line, column.second});
                if (beside == all.end()) continue;
                for (const std::int32_t other : beside->second) {
                    const Exit exit{{column, floor}, {beside->first, other}};
                    if (Connected(solids, body, exit.first, exit.second)) connected.insert(exit);
                }
            }
        }
        CHECK(exits[0] == connected);
        over += connected.size();
    }
    MESSAGE("halved " << halved << ", refused " << refused << ", went on over " << over << " sides, " << single << " of single cells");
    CHECK(refused <= 3);
    CHECK(over > 3000);
    CHECK(single > 40);
}

// Recast takes minutes over a region with thousands of corners. A comb with n teeth is one region of 4 n + 4.
TEST_CASE("surface: a region of more than a thousand corners is cut the second way") {
    const auto comb = [](const std::int32_t teeth, const std::int32_t length) {
        const std::int32_t side = 4 * teeth + 2;
        return Build({{{0, -16, 0}, {side, 0, length}}}, {{0, -16, 0}, {side, 64, length}}, {0, 20, 8},
                     [](const Vec3i cell) { return cell.z < 2 || cell.x % 4 < 2; });
    };
    CHECK_FALSE(comb(249, 6).surface.watershedRefused.has_value());
    // So long that Recast has numbers enough only because a tooth goes on with the same one.
    const Built more = comb(250, 300);
    REQUIRE(more.surface.watershedRefused.has_value());
    CHECK(more.surface.watershedRefused->message == "a region has too many corners");
    CheckExact(more, 8);
}

// More pillars than Recast has numbers for regions, in a volume it does take.
TEST_CASE("surface: more detail than Recast can number is refused") {
    constexpr std::int32_t kPillars = 190;
    constexpr std::int32_t kSide = 6 * kPillars + 6;
    std::vector<CellBox> solids{Floor(kSide)};
    for (std::int32_t z = 0; z < kPillars; ++z) {
        for (std::int32_t x = 0; x < kPillars; ++x) solids.push_back({{6 * x + 5, 0, 6 * z + 5}, {6 * x + 6, 30, 6 * z + 6}});
    }
    const auto surface = BuildWalkableSurface({Volume(kSide), solids, {1, 20, 8}, {}});
    REQUIRE_FALSE(surface.has_value());
    CHECK(surface.error().message == "too many regions");
}

// Recast writes past its array there: one entry for each run in a row, on all storeys, as many as the longer side has cells.
TEST_CASE("surface: more runs of floor in a row than Recast has room for are refused") {
    const auto strips = [](const std::int32_t count) {
        std::vector<CellBox> solids;
        for (std::int32_t i = 0; i < count; ++i) solids.push_back({{2 * (i % 4), 32 * (i / 4), 0}, {2 * (i % 4) + 1, 32 * (i / 4) + 1, 8}});
        return BuildWalkableSurface({{{0, 0, 0}, {8, 64, 8}}, solids, {0, 20, 8}, {}});
    };
    CHECK(strips(7).has_value());
    CHECK(strips(8).error().message == "too many regions");
}

TEST_CASE("surface: more floors over one another than Recast can tell apart are refused") {
    const auto plates = [](const std::int32_t count) {
        std::vector<CellBox> solids;
        for (std::int32_t i = 0; i < count; ++i) solids.push_back({{0, 8 * i, 0}, {4, 8 * i + 1, 4}});
        return BuildWalkableSurface({{{0, 0, 0}, {4, 8 * count, 4}}, solids, {0, 4, 1}, {}});
    };
    const auto most = plates(63);
    REQUIRE(most.has_value());
    CHECK(DoubleArea(*most) == 2 * 63 * 4 * 4);
    // Recast says so in its log only, and past 255 not even there.
    CHECK_FALSE(plates(64).has_value());
    CHECK(plates(300).error().message == "at most 16777216 floors are taken, 255 of them over one another");
    CHECK(FloorsFit(16777216, 255));
    CHECK_FALSE(FloorsFit(16777217, 255));
    CHECK_FALSE(FloorsFit(16777216, 256));
}

TEST_CASE("surface: a body is as high as Recast can measure, or refused with the limit") {
    const std::vector<CellBox> steps{Floor(20), {{10, 0, 0}, {20, 8, 20}}};
    CHECK(DoubleArea(Build(steps, Volume(20), {2, 247, 8}).surface) == 2 * 16 * 16);
    const auto refused = BuildWalkableSurface({Volume(20), steps, {2, 248, 8}, {}});
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == RecastErrorCode::InvalidRequest);
    CHECK(refused.error().message == "a body's height and step are at most 255 cells together, not 248 and 8");
}

TEST_CASE("surface: what it does not take is refused") {
    const std::vector<CellBox> floor{Floor(20)};
    const auto code = [&](const CellBox& volume, const std::vector<CellBox>& solids, const WalkableBody& body) {
        const auto built = BuildWalkableSurface({volume, solids, body, {}});
        return built ? std::string("built") : std::string(ToString(built.error().code));
    };
    CHECK(code(Volume(20), floor, kBody) == "built");
    CHECK(code({{0, 0, 0}, {kMaxSurfaceSide, kMaxSurfaceHeight, 10}}, {}, kBody) == "built");
    CHECK(code({{0, 0, 0}, {0, 10, 10}}, {}, kBody) == "InvalidRequest");
    CHECK(code({{0, 0, 0}, {kMaxSurfaceSide + 1, 10, 10}}, {}, kBody) == "InvalidRequest");
    CHECK(code({{0, 0, 0}, {10, 10, kMaxSurfaceSide + 1}}, {}, kBody) == "InvalidRequest");
    CHECK(code({{0, 0, 0}, {10, kMaxSurfaceHeight + 1, 10}}, {}, kBody) == "InvalidRequest");
    CHECK(code(Volume(19), floor, kBody) == "InvalidRequest");
    CHECK(code(Volume(20), {{{1, 1, 1}, {1, 2, 2}}}, kBody) == "InvalidRequest");
    CHECK(code(Volume(20), floor, {-1, 20, 8}) == "InvalidRequest");
    CHECK(code(Volume(20), floor, {128, 20, 8}) == "InvalidRequest");
    CHECK(code(Volume(20), floor, {2, 0, 0}) == "InvalidRequest");
    CHECK(code(Volume(20), floor, {2, 20, 20}) == "InvalidRequest");
    CHECK(code(Volume(20), floor, {2, 20, -1}) == "InvalidRequest");
}
