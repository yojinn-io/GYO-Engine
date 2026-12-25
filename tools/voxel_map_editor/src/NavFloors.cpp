#include "NavFloors.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace voxel_map_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace Nav = GYO::Engine::Navigation;
namespace Recast = GYO::Plugins::Recast;

// Cells of one region at one height, in (x, z): from minimum up to, not including, maximum.
struct FloorRectangle final {
    std::uint32_t region = 0;
    std::int32_t y = 0;
    Math::Vec2i minimum{};
    Math::Vec2i maximum{};
};

// Cells of one region at one height, by z, then x: from the first one left, as wide as there are cells, then as deep.
void JoinCells(const std::span<const Recast::WalkableCell> cells, std::vector<FloorRectangle>& out) {
    std::vector<bool> joined(cells.size());
    // How many cells from this one on, at most so many, lie side by side and are not joined yet.
    const auto run = [&](const std::size_t first, const std::size_t most) {
        std::size_t length = 0;
        while (length < most && first + length < cells.size() && !joined[first + length] && cells[first + length].at.z == cells[first].at.z &&
               cells[first + length].at.x == cells[first].at.x + static_cast<std::int32_t>(length)) {
            ++length;
        }
        return length;
    };
    const auto cellAt = [&](const std::int32_t x, const std::int32_t z) {
        const auto found = std::lower_bound(cells.begin(), cells.end(), std::pair{z, x}, [](const Recast::WalkableCell& cell, const auto& at) {
            return std::pair{cell.at.z, cell.at.x} < at;
        });
        return static_cast<std::size_t>(found - cells.begin());
    };
    for (std::size_t first = 0; first < cells.size(); ++first) {
        if (joined[first]) continue;
        const Math::Vec3i at = cells[first].at;
        const std::size_t width = run(first, cells.size());
        std::int32_t end = at.z;
        for (std::size_t row = first; run(row, width) == width && cells[row].at.x == at.x && cells[row].at.z == end; row = cellAt(at.x, end)) {
            std::fill_n(joined.begin() + static_cast<std::ptrdiff_t>(row), width, true);
            ++end;
        }
        out.push_back({cells[first].region, at.y, {at.x, at.z}, {at.x + static_cast<std::int32_t>(width), end}});
    }
}

std::vector<FloorRectangle> FloorsOf(std::vector<Recast::WalkableCell> cells) {
    std::sort(cells.begin(), cells.end(), [](const Recast::WalkableCell& a, const Recast::WalkableCell& b) {
        return std::tie(a.region, a.at.y, a.at.z, a.at.x) < std::tie(b.region, b.at.y, b.at.z, b.at.x);
    });
    std::vector<FloorRectangle> floors;
    for (std::size_t first = 0; first < cells.size();) {
        std::size_t end = first;
        while (end < cells.size() && cells[end].region == cells[first].region && cells[end].at.y == cells[first].at.y) ++end;
        JoinCells(std::span(cells).subspan(first, end - first), floors);
        first = end;
    }
    return floors;
}

// Twice the area a convex counter-clockwise polygon and a floor share: the polygon cut off along each side of the floor.
double DoubleSharedArea(const std::vector<Math::Vec3i>& corners, const FloorRectangle& floor) {
    using Point = std::pair<double, double>;
    std::vector<Point> left;
    for (const Math::Vec3i& corner : corners) left.push_back({corner.x, corner.z});
    // inside: how far a point is on the floor's side of a line.
    const auto cut = [&left](const auto& inside) {
        std::vector<Point> kept;
        for (std::size_t i = 0; i < left.size(); ++i) {
            const Point& from = left[i];
            const Point& to = left[(i + 1) % left.size()];
            const double a = inside(from);
            const double b = inside(to);
            if (a >= 0.0) kept.push_back(from);
            if ((a > 0.0 && b < 0.0) || (a < 0.0 && b > 0.0)) {
                const double t = a / (a - b);
                kept.push_back({from.first + (to.first - from.first) * t, from.second + (to.second - from.second) * t});
            }
        }
        left = std::move(kept);
    };
    cut([&](const Point& at) { return at.first - floor.minimum.x; });
    cut([&](const Point& at) { return floor.maximum.x - at.first; });
    cut([&](const Point& at) { return at.second - floor.minimum.y; });
    cut([&](const Point& at) { return floor.maximum.y - at.second; });
    double area = 0.0;
    for (std::size_t i = 1; i + 1 < left.size(); ++i) {
        area += (left[i].first - left[0].first) * (left[i + 1].second - left[0].second) -
                (left[i].second - left[0].second) * (left[i + 1].first - left[0].first);
    }
    return area;
}

double DoubleArea(const std::vector<Math::Vec3i>& corners) {
    std::int64_t area = 0;
    for (std::size_t i = 1; i + 1 < corners.size(); ++i) {
        const Math::Vec3i a = corners[i] - corners[0];
        const Math::Vec3i b = corners[i + 1] - corners[0];
        area += std::int64_t{a.x} * b.z - std::int64_t{a.z} * b.x;
    }
    return static_cast<double>(area);
}

double DoubleArea(const FloorRectangle& floor) {
    const Math::Vec2i size = floor.maximum - floor.minimum;
    return 2.0 * size.x * size.y;
}

Error NotTheFloors(const char* const which, const std::size_t index) {
    return Error::Make(ErrorCode::BuildRefused, "the floors are not what the polygons are over: a fault of this tool, not of the map",
                       std::string(which) + "[" + std::to_string(index) + "]");
}

} // namespace

Result<Nav::NavTileDocument> TileOf(const Nav::NavTileKey at, const Recast::WalkableSurface& surface) {
    // Doubled, in cells: above what rounding adds up to over a whole tile, and below what a missing cell leaves.
    constexpr double kSameArea = 1e-4;
    // The least a polygon and a floor share, if anything, is 1 / (4096 x 4096): what a side between whole points cuts off
    // a corner. Rounding alone stays below this.
    constexpr double kNoArea = 1e-8;
    Nav::NavTileDocument tile{at, surface.vertices, surface.polygons, {}, {}, {}, {}};

    std::vector<FloorRectangle> floors = FloorsOf(surface.cells);
    // A single cell has no polygon (WalkableSurface::cells), so nobody can be sent to its floor.
    std::set<std::uint32_t> noPolygon;
    std::map<std::uint32_t, int> cells;
    for (const Recast::WalkableCell& cell : surface.cells) ++cells[cell.region];
    for (const auto& [region, count] : cells) {
        if (count == 1) noPolygon.insert(region);
    }
    for (const std::uint32_t region : surface.regions) noPolygon.erase(region);
    std::erase_if(floors, [&](const FloorRectangle& floor) { return noPolygon.contains(floor.region); });

    std::map<std::tuple<std::int32_t, std::int32_t, std::int32_t>, std::uint32_t> known;
    const auto key = [](const Math::Vec3i corner) { return std::tuple{corner.x, corner.y, corner.z}; };
    for (std::size_t v = 0; v < surface.vertices.size(); ++v) known.try_emplace(key(surface.vertices[v]), static_cast<std::uint32_t>(v));
    for (const FloorRectangle& floor : floors) {
        Nav::NavPolygon& corners = tile.floors.emplace_back();
        for (const Math::Vec3i corner : {Math::Vec3i{floor.minimum.x, floor.y, floor.minimum.y}, Math::Vec3i{floor.maximum.x, floor.y, floor.minimum.y},
                                         Math::Vec3i{floor.maximum.x, floor.y, floor.maximum.y}, Math::Vec3i{floor.minimum.x, floor.y, floor.maximum.y}}) {
            const auto [found, added] = known.try_emplace(key(corner), static_cast<std::uint32_t>(tile.vertices.size()));
            if (added) tile.vertices.push_back(corner);
            corners.push_back(found->second);
        }
    }

    std::vector<double> covered(floors.size());
    for (std::size_t p = 0; p < surface.polygons.size(); ++p) {
        std::vector<Math::Vec3i> corners;
        for (const std::uint32_t vertex : surface.polygons[p]) corners.push_back(surface.vertices[vertex]);
        std::vector<std::uint32_t>& under = tile.polygonFloors.emplace_back();
        double found = 0.0;
        const auto ofRegion = std::ranges::equal_range(floors, surface.regions[p], {}, &FloorRectangle::region);
        for (const FloorRectangle& floor : ofRegion) {
            const auto index = static_cast<std::size_t>(&floor - floors.data());
            const double shared = DoubleSharedArea(corners, floor);
            found += shared;
            covered[index] += shared;
            if (shared > kNoArea) under.push_back(static_cast<std::uint32_t>(index));
        }
        if (std::abs(found - DoubleArea(corners)) > kSameArea) return Base::Err(NotTheFloors("polygons", p));
    }
    for (std::size_t f = 0; f < floors.size(); ++f) {
        if (std::abs(covered[f] - DoubleArea(floors[f])) > kSameArea) return Base::Err(NotTheFloors("floors", f));
    }
    return tile;
}

} // namespace voxel_map_editor
