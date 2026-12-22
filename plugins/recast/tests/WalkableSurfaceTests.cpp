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
#include <utility>
#include <vector>

// The Recast Plugin's contract (navigation.zh-Hant.md): the polygons are the cells kept, on small worlds whose answer is
// counted by hand and on random ones, and the requests it refuses.

using namespace GYO::Plugins::Recast;
using GYO::Engine::Math::Vec3i;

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
            for (const Column offset : {Column{1, 0}, Column{-1, 0}, Column{0, 1}, Column{0, -1}}) {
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

// And the same area.
void CheckExact(const Built& built, const std::int32_t maxStep) {
    CHECK(DoubleArea(built.surface) == 2 * ConnectedCells(built, maxStep));
    CheckPolygons(built);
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

TEST_CASE("surface: nowhere to stand is an empty surface") {
    CHECK(Build({}, Volume(20), kBody).surface.polygons.empty());
    CHECK(Build({Floor(4)}, Volume(20), kBody).surface.polygons.empty());
    CHECK(Build({Floor(20)}, Volume(20), kBody, [](Vec3i) { return false; }).surface.polygons.empty());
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
        CheckExact(Build(solids, Volume(side), body), body.maxStep);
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

// Boxes of any size and cells refused one by one: far finer than a map. Recast cannot cut every one of these
// into polygons, either way; then it has to say so and where, never give a surface that is not the cells.
TEST_CASE("surface: on worlds as fine as a cell it is the cells kept, or refused with the place") {
    Shapes shapes;
    constexpr int kWorlds = 600;
    int refused = 0;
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
            CHECK(surface.error().code == RecastErrorCode::BuildFailed);
            CHECK(surface.error().where.has_value());
            continue;
        }
        built.surface = *surface;
        if (surface->watershedRefused) ++secondWay;
        CheckPolygons(built);
        const std::int64_t missing = 2 * ConnectedCells(built, body.maxStep) - DoubleArea(built.surface);
        CHECK(missing >= 0);
        cells += ConnectedCells(built, body.maxStep);
        lost += missing / 2;
        Count(shapes, built, solids, body, side);
    }
    MESSAGE("refused " << refused << " of " << kWorlds << ", cut the second way " << secondWay << ", lost " << lost << " of " << cells << " cells; lone holes " << shapes.loneHoles
                       << ", corners " << shapes.corners << ", low ceilings " << shapes.lowCeilings << ", narrows " << shapes.narrows);
    // Each of the three ends is met: as usual, the second way, refused.
    CHECK(refused > 0);
    CHECK(secondWay > kWorlds / 10);
    CHECK(refused + secondWay < kWorlds);
    CHECK(refused <= kWorlds / 50);
    CHECK(lost <= cells / 10000);
    CHECK(shapes.loneHoles > kWorlds);
    CHECK(shapes.corners > kWorlds);
    CHECK(shapes.lowCeilings > kWorlds);
    CHECK(shapes.narrows > kWorlds);
}

TEST_CASE("surface: what it does not take is refused") {
    const std::vector<CellBox> floor{Floor(20)};
    const auto code = [&](const CellBox& volume, const std::vector<CellBox>& solids, const WalkableBody& body) {
        const auto built = BuildWalkableSurface({volume, solids, body, {}});
        return built ? std::string("built") : std::string(ToString(built.error().code));
    };
    CHECK(code(Volume(20), floor, kBody) == "built");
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
