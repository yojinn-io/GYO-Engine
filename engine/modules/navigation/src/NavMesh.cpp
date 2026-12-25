#include "engine/navigation/NavMesh.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>

#include "Surface.hpp"
#include "engine/base/Assert.hpp"

namespace GYO::Engine::Navigation {

namespace {

// The point of a convex polygon of these vertices nearest sideways to point, at the polygon's height there.
Math::Vec3d NearestIn(const NavMesh& mesh, const std::span<const std::uint32_t> vertices, const Math::Vec3d& point) {
    const std::size_t count = vertices.size();
    const auto vertex = [&](const std::size_t i) -> const Math::Vec3d& { return mesh.Vertex(vertices[i]); };
    const Math::Vec3d& apex = vertex(0);
    // Over the polygon: the height of the fan's triangle there.
    for (std::size_t i = 1; i + 1 < count; ++i) {
        const Math::Vec3d& b = vertex(i);
        const Math::Vec3d& c = vertex(i + 1);
        const double area = Detail::Turn(apex, b, c);
        const double u = Detail::Turn(apex, point, c);
        const double v = Detail::Turn(apex, b, point);
        if (area > 0.0 && u >= 0.0 && v >= 0.0 && u + v <= area) {
            return {point.x, apex.y + ((b.y - apex.y) * u + (c.y - apex.y) * v) / area, point.z};
        }
    }
    // Beside it: the nearest point of its sides.
    Math::Vec3d nearest{};
    double shortest = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        const Math::Vec3d on = Detail::NearestOnSegment(vertex(i), vertex((i + 1) % count), point);
        const double distance = Detail::SidewaysSquared(on, point);
        if (i == 0 || distance < shortest) {
            nearest = on;
            shortest = distance;
        }
    }
    return nearest;
}

constexpr double kInfinity = std::numeric_limits<double>::infinity();
// Of nothing: around it and any other, it is the other.
constexpr NavMesh::Extent kNoExtent{kInfinity, kInfinity, -kInfinity, -kInfinity};

NavMesh::Extent Around(const NavMesh::Extent& a, const NavMesh::Extent& b) {
    return {std::min(a.minimumX, b.minimumX), std::min(a.minimumZ, b.minimumZ), std::max(a.maximumX, b.maximumX), std::max(a.maximumZ, b.maximumZ)};
}

// To the nearest point of an extent, squared: nothing in it is nearer.
double AwaySquared(const NavMesh::Extent& extent, const Math::Vec3d& point) {
    const double x = std::max({extent.minimumX - point.x, 0.0, point.x - extent.maximumX});
    const double z = std::max({extent.minimumZ - point.z, 0.0, point.z - extent.maximumZ});
    return x * x + z * z;
}

// The floor a point stands on, of those it is shown: the nearest sideways, then in height, then the lowest index.
class Standing final {
public:
    Standing(const NavMesh& mesh, const Math::Vec3d& point) : mesh_(mesh), point_(point), height_(point.y) {}

    void Consider(const std::uint32_t floor) {
        const Math::Vec3d on = NearestIn(mesh_, mesh_.Floor(floor), point_);
        // As near as rounding leaves a point on a floor's side is on it.
        const double squared = Detail::SidewaysSquared(on, point_);
        const double away = squared < Detail::kOnSide ? 0.0 : squared;
        const double apart = std::abs(on.y - point_.y);
        if (floor_ != kNone && std::tie(away_, apart_, floor_) <= std::tie(away, apart, floor)) return;
        away_ = away;
        apart_ = apart;
        floor_ = floor;
        height_ = on.y;
    }
    [[nodiscard]] Math::Vec3d Point() const noexcept { return {point_.x, height_, point_.z}; }

private:
    static constexpr std::uint32_t kNone = 0xFFFFFFFFU;

    const NavMesh& mesh_;
    Math::Vec3d point_;
    double away_ = 0.0;
    double apart_ = 0.0;
    double height_;
    std::uint32_t floor_ = kNone;
};

// Which floor it is on, and so its height, is asked by OnFloorUnder.
Math::Vec3d NearestSideways(const NavMesh& mesh, const std::uint32_t polygon, const Math::Vec3d& point) {
    return NearestIn(mesh, mesh.Polygon(polygon), point);
}

// on: a point of the polygon; height: which of the floors that meet there.
Math::Vec3d OnFloorUnder(const NavMesh& mesh, const std::uint32_t polygon, const Math::Vec3d& on, const double height) {
    Standing standing(mesh, {on.x, height, on.z});
    for (const std::uint32_t floor : mesh.FloorsUnder(polygon)) standing.Consider(floor);
    return standing.Point();
}

// Every vertex of a polygon at the height of a floor there. Several can meet in it: the one nearest to the vertex's own
// height, of all the polygons of its tile that have it, so that a path turning there gives the same point whichever it goes
// over.
std::vector<Math::Vec3d> CornersOnFloor(const NavMesh& mesh, const std::span<const Math::Vec3d> vertices) {
    std::vector<Standing> standing;
    standing.reserve(vertices.size());
    for (const Math::Vec3d& vertex : vertices) standing.emplace_back(mesh, vertex);
    for (std::uint32_t polygon = 0; polygon < mesh.PolygonCount(); ++polygon) {
        for (const std::uint32_t vertex : mesh.Polygon(polygon)) {
            for (const std::uint32_t floor : mesh.FloorsUnder(polygon)) standing[vertex].Consider(floor);
        }
    }
    std::vector<Math::Vec3d> corners;
    corners.reserve(standing.size());
    for (const Standing& at : standing) corners.push_back(at.Point());
    return corners;
}

// Whether a piece runs along a side of the polygon, in the side's own direction. In whole units, so exact.
bool AlongSide(const NavTileDocument& tile, const NavPolygon& polygon, const Math::Vec2i from, const Math::Vec2i to) {
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        const Math::Vec3i& a = tile.vertices[polygon[i]];
        const Math::Vec3i& b = tile.vertices[polygon[(i + 1) % polygon.size()]];
        const std::int64_t dx = b.x - a.x;
        const std::int64_t dz = b.z - a.z;
        const auto off = [&](const Math::Vec2i at) { return dx * (at.y - a.z) - dz * (at.x - a.x); };
        const auto along = [&](const Math::Vec2i at) { return dx * (at.x - a.x) + dz * (at.y - a.z); };
        if (off(from) == 0 && off(to) == 0 && 0 <= along(from) && along(from) < along(to) && along(to) <= dx * dx + dz * dz) return true;
    }
    return false;
}

// Heights this far apart, in units, are the same: what is left over from adding up products.
constexpr double kSameUnits = 1.0e-6;

// The two sides of the seam between two tiles, whose polygons and floors are in the mesh already.
struct SeamSides final {
    const NavMesh& mesh;
    const NavTileDocument& here;
    const NavTileDocument& there;
    std::uint32_t firstHere = 0;
    std::uint32_t firstThere = 0;
    // In the world.
    double step = 0.0;
    double horizontal = 0.0;

    [[nodiscard]] std::uint32_t Here(const NavSeamPiece& piece) const { return firstHere + piece.polygon; }
    [[nodiscard]] std::uint32_t There(const NavSeamPiece& piece) const { return firstThere + piece.across; }

    // Calls visit(floor, y) with the height of every floor under a polygon that touches a point.
    template <class Visit>
    void EachFloorAt(const std::uint32_t polygon, const Math::Vec2i at, const Visit& visit) const {
        const Math::Vec3d point{at.x * horizontal, 0.0, at.y * horizontal};
        for (const std::uint32_t floor : mesh.FloorsUnder(polygon)) {
            const Math::Vec3d on = NearestIn(mesh, mesh.Floor(floor), point);
            if (Detail::SidewaysSquared(on, point) < Detail::kOnSide) visit(floor, on.y);
        }
    }
    // The heights at both ends of a piece, of each floor under the polygon that is under the whole of it.
    [[nodiscard]] std::vector<std::pair<double, double>> FloorsAlong(const std::uint32_t polygon, const NavSeamPiece& piece) const {
        std::vector<std::pair<double, double>> floors;
        EachFloorAt(polygon, piece.from, [&](const std::uint32_t floor, const double from) {
            EachFloorAt(polygon, piece.to, [&](const std::uint32_t same, const double to) {
                if (same == floor) floors.push_back({from, to});
            });
        });
        return floors;
    }

    // The part of T9 a piece breaks, or null.
    [[nodiscard]] const char* Broken(const NavSeamPiece& piece) const {
        if (piece.across >= there.polygons.size()) return "T9: a polygon the other tile does not have";
        if (!AlongSide(here, here.polygons[piece.polygon], piece.from, piece.to)) return "T9: not along a side of the polygon";
        if (!AlongSide(there, there.polygons[piece.across], piece.to, piece.from)) return "T9: not against a side of the other tile's polygon";
        for (const auto& [from, to] : FloorsAlong(Here(piece), piece)) {
            for (const auto& [otherFrom, otherTo] : FloorsAlong(There(piece), piece)) {
                if (std::abs(from - otherFrom) <= step && std::abs(to - otherTo) <= step) return nullptr;
            }
        }
        return "T9: no floors along the whole piece that are within a step of each other";
    }

    // An end of a way through, on the higher floor there: what a body passing it steps on.
    [[nodiscard]] Math::Vec3d OnHighest(const NavSeamPiece& piece, const Math::Vec2i at) const {
        double highest = -kInfinity;
        for (const std::uint32_t polygon : {Here(piece), There(piece)}) {
            EachFloorAt(polygon, at, [&](std::uint32_t, const double y) { highest = std::max(highest, y); });
        }
        return {at.x * horizontal, highest, at.y * horizontal};
    }
};

// The ways through a seam: a piece that goes straight on from the one before it, between the same polygons, is one with it.
// In pieces, every end of one would hold a path that only wants to go across.
std::vector<NavSeamPiece> JoinedPieces(const std::vector<NavSeamPiece>& pieces) {
    std::vector<NavSeamPiece> ways;
    for (const NavSeamPiece& piece : pieces) {
        if (!ways.empty()) {
            NavSeamPiece& last = ways.back();
            const Math::Vec2i before = last.to - last.from;
            const Math::Vec2i after = piece.to - piece.from;
            const bool straight = std::int64_t{before.x} * after.y == std::int64_t{before.y} * after.x;
            if (last.polygon == piece.polygon && last.across == piece.across && last.to == piece.from && straight) {
                last.to = piece.to;
                continue;
            }
        }
        ways.push_back(piece);
    }
    return ways;
}

// The exits of each polygon.
using ExitLists = std::vector<std::vector<NavMesh::Exit>>;

// Gives a corner of a polygon the highest height of all the ways that meet there, going round it from polygon to polygon.
// Tiles each give it a height of their own, and a path turns at whichever way it comes to first: the way back would turn at
// another height.
void LevelCorner(ExitLists& exits, const std::uint32_t polygon, const Math::Vec3d corner) {
    std::vector<std::uint32_t> around{polygon};
    std::vector<double*> heights;
    double highest = -kInfinity;
    for (std::size_t i = 0; i < around.size(); ++i) {
        for (NavMesh::Exit& exit : exits[around[i]]) {
            for (Math::Vec3d* const end : {&exit.left, &exit.right}) {
                if (end->x != corner.x || end->z != corner.z) continue;
                heights.push_back(&end->y);
                highest = std::max(highest, end->y);
                if (std::find(around.begin(), around.end(), exit.polygon) == around.end()) around.push_back(exit.polygon);
            }
        }
    }
    for (double* const height : heights) *height = highest;
}

// Where two polygons of a tile share a side; corners are the vertices on the floor.
void AddSideExits(const NavMesh& mesh, const std::vector<Math::Vec3d>& corners, ExitLists& exits) {
    for (const NavMesh::Tile& tile : mesh.Tiles()) {
        const auto eachSide = [&](const auto& visit) {
            for (std::uint32_t polygon = tile.first; polygon < tile.end; ++polygon) {
                const std::span<const std::uint32_t> vertices = mesh.Polygon(polygon);
                for (std::size_t i = 0; i < vertices.size(); ++i) visit(polygon, vertices[i], vertices[(i + 1) % vertices.size()]);
            }
        };
        const auto side = [](const std::uint32_t from, const std::uint32_t to) { return (std::uint64_t{from} << 32U) | to; };
        // The polygon that has each directed side; its neighbour has the side the other way round.
        std::unordered_map<std::uint64_t, std::uint32_t> polygonOf;
        eachSide([&](const std::uint32_t polygon, const std::uint32_t from, const std::uint32_t to) { polygonOf.emplace(side(from, to), polygon); });
        eachSide([&](const std::uint32_t polygon, const std::uint32_t from, const std::uint32_t to) {
            const auto across = polygonOf.find(side(to, from));
            // Counter-clockwise, so the side runs from the walker's right to the left.
            if (across != polygonOf.end()) exits[polygon].push_back({across->second, corners[to], corners[from]});
        });
    }
}

// Where two tiles meet; the error is the first piece that breaks T9.
std::optional<NavigationError> AddSeamExits(const NavMesh& mesh, const NavMeshDocument& document,
                                            const std::span<const NavTileDocument* const> tiles, ExitLists& exits) {
    const double step = (StepUnits(document.body.maxStep, document.verticalUnit) + kSameUnits) * document.verticalUnit;
    std::vector<std::pair<std::uint32_t, Math::Vec3d>> ends;
    for (std::size_t t = 0; t < tiles.size(); ++t) {
        for (std::size_t s = 0; s < tiles[t]->seams.size(); ++s) {
            const NavSeam& seam = tiles[t]->seams[s];
            const auto refused = [&](const char* const message, const std::string& where) {
                return NavigationError::Make(NavigationErrorCode::InvalidNavTile, message,
                                             document.tiles[t].file + ": seams[" + std::to_string(s) + "]" + where);
            };
            const auto found = std::find_if(tiles.begin(), tiles.end(), [&](const NavTileDocument* const tile) { return tile->at == seam.tile; });
            if (found == tiles.end()) return refused("T9: a tile the index does not have", ".tile");
            const auto other = static_cast<std::size_t>(found - tiles.begin());
            const SeamSides sides{mesh, *tiles[t], *tiles[other], mesh.Tiles()[t].first, mesh.Tiles()[other].first, step, document.horizontalUnit};
            for (std::size_t p = 0; p < seam.pieces.size(); ++p) {
                if (const char* const broken = sides.Broken(seam.pieces[p])) return refused(broken, ".pieces[" + std::to_string(p) + "]");
            }
            for (const NavSeamPiece& way : JoinedPieces(seam.pieces)) {
                const std::uint32_t here = sides.Here(way);
                const std::uint32_t there = sides.There(way);
                const Math::Vec3d from = sides.OnHighest(way, way.from);
                const Math::Vec3d to = sides.OnHighest(way, way.to);
                exits[here].push_back({there, to, from});
                exits[there].push_back({here, from, to});
                ends.push_back({here, from});
                ends.push_back({here, to});
            }
        }
    }
    // Once every way is there. Inside a tile the ways that meet at a corner have one height already.
    for (const auto& [polygon, end] : ends) LevelCorner(exits, polygon, end);
    return std::nullopt;
}

} // namespace

NavigationResult<NavMesh> NavMesh::Build(const NavMeshDocument& document, const std::span<const NavTileDocument* const> tiles) {
    GYO_ASSERT(tiles.size() == document.tiles.size());
    NavMesh mesh;
    mesh.body_ = document.body;
    mesh.mapSha256_ = document.mapSha256;
    const double horizontal = document.horizontalUnit;
    const double vertical = document.verticalUnit;
    for (std::size_t t = 0; t < tiles.size(); ++t) {
        const NavTileDocument& tile = *tiles[t];
        const NavTileEntry& entry = document.tiles[t];
        if (tile.at != entry.at || tile.textSha256 != entry.sha256) {
            return Base::Err(NavigationError::Make(NavigationErrorCode::InvalidNavTile,
                                                   "the tile is not the one the index names (its at or its SHA-256)", entry.file));
        }
        GYO_ASSERT(tile.polygonFloors.size() == tile.polygons.size());
        const auto firstVertex = static_cast<std::uint32_t>(mesh.vertices_.size());
        for (const Math::Vec3i& v : tile.vertices) mesh.vertices_.push_back({v.x * horizontal, v.y * vertical, v.z * horizontal});
        Tile part{static_cast<std::uint32_t>(mesh.PolygonCount()), 0, kNoExtent};
        for (const NavPolygon& polygon : tile.polygons) {
            Extent extent = kNoExtent;
            for (const std::uint32_t vertex : polygon) {
                mesh.polygonVertices_.push_back(firstVertex + vertex);
                const Math::Vec3d& at = mesh.vertices_[firstVertex + vertex];
                extent = Around(extent, {at.x, at.z, at.x, at.z});
            }
            mesh.extents_.push_back(extent);
            part.extent = Around(part.extent, extent);
            mesh.firstVertex_.push_back(static_cast<std::uint32_t>(mesh.polygonVertices_.size()));
        }
        part.end = static_cast<std::uint32_t>(mesh.PolygonCount());
        mesh.tiles_.push_back(part);
        const auto firstFloor = static_cast<std::uint32_t>(mesh.firstFloorVertex_.size() - 1);
        for (const NavPolygon& floor : tile.floors) {
            for (const std::uint32_t vertex : floor) mesh.floorVertices_.push_back(firstVertex + vertex);
            mesh.firstFloorVertex_.push_back(static_cast<std::uint32_t>(mesh.floorVertices_.size()));
        }
        for (const std::vector<std::uint32_t>& floors : tile.polygonFloors) {
            for (const std::uint32_t floor : floors) mesh.floorsUnder_.push_back(firstFloor + floor);
            mesh.firstFloorUnder_.push_back(static_cast<std::uint32_t>(mesh.floorsUnder_.size()));
        }
    }

    std::vector<std::vector<Exit>> exits(mesh.PolygonCount());
    AddSideExits(mesh, CornersOnFloor(mesh, mesh.vertices_), exits);
    if (auto broken = AddSeamExits(mesh, document, tiles, exits)) return Base::Err(std::move(*broken));
    for (const std::vector<Exit>& ways : exits) {
        mesh.exits_.insert(mesh.exits_.end(), ways.begin(), ways.end());
        mesh.firstExit_.push_back(static_cast<std::uint32_t>(mesh.exits_.size()));
    }
    return mesh;
}

namespace Detail {

Math::Vec3d NearestOnSegment(const Math::Vec3d& from, const Math::Vec3d& to, const Math::Vec3d& point) {
    const double dx = to.x - from.x;
    const double dz = to.z - from.z;
    const double squared = dx * dx + dz * dz;
    const double t = squared > 0.0 ? std::clamp(((point.x - from.x) * dx + (point.z - from.z) * dz) / squared, 0.0, 1.0) : 0.0;
    return from + (to - from) * t;
}

SurfacePoint NearestInPolygon(const NavMesh& mesh, const std::uint32_t polygon, const Math::Vec3d& point) {
    const Math::Vec3d on = NearestSideways(mesh, polygon, point);
    return {OnFloorUnder(mesh, polygon, on, point.y), polygon};
}

std::optional<SurfacePoint> NearestOnSurface(const NavMesh& mesh, const Math::Vec3d& point, const SearchReach reach) {
    const double sideways = static_cast<double>(reach.horizontal) * reach.horizontal;
    std::optional<SurfacePoint> nearest;
    double shortest = 0.0;
    for (const NavMesh::Tile& tile : mesh.Tiles()) {
        if (AwaySquared(tile.extent, point) > sideways) continue;
        for (std::uint32_t polygon = tile.first; polygon < tile.end; ++polygon) {
            if (AwaySquared(mesh.ExtentOf(polygon), point) > sideways) continue;
            const Math::Vec3d on = NearestSideways(mesh, polygon, point);
            if (SidewaysSquared(on, point) > sideways) continue;
            const Math::Vec3d position = OnFloorUnder(mesh, polygon, on, point.y);
            if (std::abs(position.y - point.y) > reach.vertical) continue;
            const double distance = Math::LengthSquared(position - point);
            if (!nearest || distance < shortest) {
                nearest = SurfacePoint{position, polygon};
                shortest = distance;
            }
        }
    }
    return nearest;
}

std::optional<NavigationError> CheckReach(const SearchReach reach) {
    const auto valid = [](const float value) { return std::isfinite(value) && value >= 0.0F; };
    if (valid(reach.horizontal) && valid(reach.vertical)) return std::nullopt;
    return NavigationError::Make(NavigationErrorCode::InvalidQuery, "a reach that is not finite and 0 or more");
}

std::optional<NavigationError> CheckPoint(const Math::Vec3d& point, const char* const name) {
    if (Math::IsFinite(point)) return std::nullopt;
    return NavigationError::Make(NavigationErrorCode::InvalidQuery, "a coordinate that is not finite", name);
}

} // namespace Detail

NavigationResult<std::optional<Math::Vec3>> NearestPoint(const NavMesh& mesh, const Math::Vec3 point, const SearchReach reach) {
    const Math::Vec3d from = Math::ToVec3d(point);
    if (auto invalid = Detail::CheckPoint(from, "point")) return Base::Err(std::move(*invalid));
    if (auto invalid = Detail::CheckReach(reach)) return Base::Err(std::move(*invalid));
    const auto nearest = Detail::NearestOnSurface(mesh, from, reach);
    if (!nearest) return std::optional<Math::Vec3>{};
    return std::optional<Math::Vec3>{Math::ToVec3(nearest->position)};
}

} // namespace GYO::Engine::Navigation
