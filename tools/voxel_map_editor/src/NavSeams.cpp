#include "NavSeams.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <map>
#include <optional>
#include <tuple>
#include <utility>

namespace voxel_map_editor::NavParts {
namespace {

// The four sides of a cell: the cell across, and where a counter-clockwise outline comes to the side and goes along it,
// all from the cell's own corner. The side opposite to i is i + 2.
struct Side final {
    Math::Vec2i across{};
    Math::Vec2i begin{};
    Math::Vec2i along{};
};
constexpr std::array<Side, 4> kSides{Side{{1, 0}, {1, 0}, {0, 1}}, Side{{0, 1}, {1, 1}, {-1, 0}}, Side{{-1, 0}, {0, 1}, {0, -1}},
                                     Side{{0, -1}, {0, 0}, {1, 0}}};

constexpr std::size_t Opposite(const std::size_t side) { return (side + 2) % kSides.size(); }

// By a cell's x and z, its side and its region: the polygon that ends there, beside another tile. A region has one cell at
// most in a column, so it is one polygon.
using PolygonsAtSides = std::map<std::tuple<std::int32_t, std::int32_t, std::size_t, std::uint32_t>, std::uint32_t>;

PolygonsAtSides PolygonsBesideOthers(const CutTile& tile, const std::size_t index, const TileCut& cut) {
    PolygonsAtSides found;
    const Nav::NavTileDocument& document = tile.document;
    for (std::uint32_t p = 0; p < document.polygons.size(); ++p) {
        const Nav::NavPolygon& polygon = document.polygons[p];
        for (std::size_t i = 0; i < polygon.size(); ++i) {
            const Math::Vec3i from = document.vertices[polygon[i]];
            const Math::Vec3i way = document.vertices[polygon[(i + 1) % polygon.size()]] - from;
            // Tiles meet along cells, never along a slanting side.
            if (way.x != 0 && way.z != 0) continue;
            const std::int32_t length = std::max(std::abs(way.x), std::abs(way.z));
            const Math::Vec2i along{way.x / length, way.z / length};
            const auto side = static_cast<std::size_t>(
                std::find_if(kSides.begin(), kSides.end(), [&](const Side& candidate) { return candidate.along == along; }) - kSides.begin());
            for (std::int32_t k = 0; k < length; ++k) {
                const Math::Vec2i cell = Math::Vec2i{from.x + k * along.x, from.z + k * along.y} - kSides[side].begin;
                const Math::Vec2i across = cell + kSides[side].across;
                if (cut.Owner(across.x, across.y) != index) found.emplace(std::tuple{cell.x, cell.y, side, tile.regions[p]}, p);
            }
        }
    }
    return found;
}

// The floor of a polygon a cell is in. Those the bake makes are rectangles from their first corner to their third.
std::uint32_t FloorOf(const Nav::NavTileDocument& document, const std::uint32_t polygon, const Math::Vec3i cell) {
    const std::vector<std::uint32_t>& floors = document.polygonFloors[polygon];
    return *std::find_if(floors.begin(), floors.end() - 1, [&](const std::uint32_t floor) {
        const Math::Vec3i low = document.vertices[document.floors[floor][0]];
        const Math::Vec3i high = document.vertices[document.floors[floor][2]];
        return low.y == cell.y && low.x <= cell.x && cell.x < high.x && low.z <= cell.z && cell.z < high.z;
    });
}

// One side of a cell a body can go over, seen from the tile the seam is written in.
struct Crossing final {
    std::uint32_t polygon = 0;
    std::uint32_t across = 0;
    std::size_t side = 0;
    // How far along the side's line it begins.
    std::int32_t place = 0;
    std::uint32_t floor = 0;
    std::uint32_t floorAcross = 0;
    Math::Vec2i from{};
};

// Crossings one after the other over the same two floors are one piece.
std::vector<Nav::NavSeamPiece> PiecesOf(std::vector<Crossing> crossings) {
    std::sort(crossings.begin(), crossings.end(), [](const Crossing& a, const Crossing& b) {
        return std::tie(a.polygon, a.across, a.side, a.place) < std::tie(b.polygon, b.across, b.side, b.place);
    });
    std::vector<Nav::NavSeamPiece> pieces;
    const Crossing* last = nullptr;
    for (const Crossing& crossing : crossings) {
        const Math::Vec2i to = crossing.from + kSides[crossing.side].along;
        const auto same = [](const Crossing& at) { return std::tie(at.polygon, at.across, at.side, at.floor, at.floorAcross); };
        if (last != nullptr && same(*last) == same(crossing) && pieces.back().to == crossing.from) {
            pieces.back().to = to;
        } else {
            pieces.push_back({crossing.polygon, crossing.across, crossing.from, to});
        }
        last = &crossing;
    }
    return pieces;
}

} // namespace

void AddSeams(std::vector<CutTile>& tiles, const TileCut& cut, const Recast::WalkableBody& body) {
    std::vector<PolygonsAtSides> polygons;
    std::map<std::pair<std::int32_t, std::int32_t>, std::vector<const CutTile::Border*>> columns;
    for (std::size_t t = 0; t < tiles.size(); ++t) {
        polygons.push_back(PolygonsBesideOthers(tiles[t], t, cut));
        for (const CutTile::Border& cell : tiles[t].border) columns[{cell.at.x, cell.at.z}].push_back(&cell);
    }
    for (std::size_t t = 0; t < tiles.size(); ++t) {
        // By the other tile. They are in key order, and so are the seams.
        std::map<std::size_t, std::vector<Crossing>> crossings;
        for (const CutTile::Border& cell : tiles[t].border) {
            for (std::size_t side = 0; side < kSides.size(); ++side) {
                const Math::Vec2i column = Math::Vec2i{cell.at.x, cell.at.z} + kSides[side].across;
                const auto beside = columns.find({column.x, column.y});
                if (beside == columns.end()) continue;
                const std::size_t other = cut.Owner(column.x, column.y);
                if (other <= t) continue;
                const auto here = polygons[t].find({cell.at.x, cell.at.z, side, cell.region});
                // A cell by itself has no polygon: nobody can be sent there.
                if (here == polygons[t].end()) continue;
                for (const CutTile::Border* const next : beside->second) {
                    const bool step = std::abs(next->at.y - cell.at.y) <= body.maxStep;
                    const bool room = std::min(next->ceiling, cell.ceiling) - std::max(next->at.y, cell.at.y) >= body.height;
                    if (!step || !room) continue;
                    const auto there = polygons[other].find({column.x, column.y, Opposite(side), next->region});
                    if (there == polygons[other].end()) continue;
                    const Math::Vec2i from = Math::Vec2i{cell.at.x, cell.at.z} + kSides[side].begin;
                    crossings[other].push_back({here->second, there->second, side, from.x * kSides[side].along.x + from.y * kSides[side].along.y,
                                                FloorOf(tiles[t].document, here->second, cell.at),
                                                FloorOf(tiles[other].document, there->second, next->at), from});
                }
            }
        }
        for (auto& [other, over] : crossings) tiles[t].document.seams.push_back({tiles[other].document.at, PiecesOf(std::move(over))});
    }
}

} // namespace voxel_map_editor::NavParts
