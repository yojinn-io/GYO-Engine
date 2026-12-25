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
std::optional<std::uint32_t> FloorOf(const Nav::NavTileDocument& document, const std::uint32_t polygon, const Math::Vec3i cell) {
    for (const std::uint32_t floor : document.polygonFloors[polygon]) {
        const Math::Vec3i low = document.vertices[document.floors[floor][0]];
        const Math::Vec3i high = document.vertices[document.floors[floor][2]];
        if (low.y == cell.y && low.x <= cell.x && cell.x < high.x && low.z <= cell.z && cell.z < high.z) return floor;
    }
    return std::nullopt;
}

std::size_t SideTo(const Math::Vec3i from, const Math::Vec3i to) {
    const Math::Vec2i across{to.x - from.x, to.z - from.z};
    return static_cast<std::size_t>(std::find_if(kSides.begin(), kSides.end(), [&](const Side& side) { return side.across == across; }) - kSides.begin());
}

// What a tile has where it goes on from a cell to one beside it.
struct Edge final {
    std::uint32_t polygon = 0;
    std::uint32_t floor = 0;
};

// By the cell and the one it goes on to, each as x, y, z.
using CellKey = std::tuple<std::int32_t, std::int32_t, std::int32_t>;
using Edges = std::map<std::pair<CellKey, CellKey>, Edge>;
CellKey KeyOf(const Math::Vec3i cell) { return {cell.x, cell.y, cell.z}; }

Error NotMet(const Nav::NavTileKey tile, const Math::Vec3i cell) {
    return BakeRefused("two tiles do not meet as their cells do: a fault of this tool, not of the map",
                       TileName(tile) + ", cell (" + std::to_string(cell.x) + ", " + std::to_string(cell.y) + ", " + std::to_string(cell.z) + ")");
}

Result<Edges> EdgesOf(const CutTile& tile, const std::size_t index, const TileCut& cut) {
    const PolygonsAtSides polygons = PolygonsBesideOthers(tile, index, cut);
    Edges edges;
    for (const Recast::WalkableExit& exit : tile.exits) {
        const auto polygon = polygons.find({exit.from.x, exit.from.z, SideTo(exit.from, exit.to), exit.region});
        const auto floor = polygon == polygons.end() ? std::nullopt : FloorOf(tile.document, polygon->second, exit.from);
        if (!floor) return Base::Err(NotMet(tile.document.at, exit.from));
        edges.emplace(std::pair{KeyOf(exit.from), KeyOf(exit.to)}, Edge{polygon->second, *floor});
    }
    return edges;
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

Result<void> AddSeams(std::vector<CutTile>& tiles, const TileCut& cut) {
    std::vector<Edges> edges;
    for (std::size_t t = 0; t < tiles.size(); ++t) {
        auto of = EdgesOf(tiles[t], t, cut);
        if (!of) return Base::Err(std::move(of).error());
        edges.push_back(std::move(*of));
    }
    for (std::size_t t = 0; t < tiles.size(); ++t) {
        // By the other tile. They are in key order, and so are the seams.
        std::map<std::size_t, std::vector<Crossing>> crossings;
        for (const Recast::WalkableExit& exit : tiles[t].exits) {
            const std::size_t other = cut.Owner(exit.to.x, exit.to.z);
            const auto across = edges[other].find({KeyOf(exit.to), KeyOf(exit.from)});
            if (across == edges[other].end()) return Base::Err(NotMet(tiles[other].document.at, exit.to));
            if (other < t) continue;
            const Edge& here = edges[t].at({KeyOf(exit.from), KeyOf(exit.to)});
            const std::size_t side = SideTo(exit.from, exit.to);
            const Math::Vec2i from = Math::Vec2i{exit.from.x, exit.from.z} + kSides[side].begin;
            crossings[other].push_back({here.polygon, across->second.polygon, side,
                                        from.x * kSides[side].along.x + from.y * kSides[side].along.y, here.floor, across->second.floor, from});
        }
        for (auto& [other, over] : crossings) tiles[t].document.seams.push_back({tiles[other].document.at, PiecesOf(std::move(over))});
    }
    return {};
}

} // namespace voxel_map_editor::NavParts
