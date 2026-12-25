#include "engine/navigation/NavMesh.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <unordered_map>
#include <utility>

#include "Surface.hpp"
#include "engine/base/Assert.hpp"

namespace GYO::Engine::Navigation {

namespace {

// The point of a convex polygon nearest sideways to point, at the polygon's height there; vertex(i) is its i-th vertex.
template <class VertexAt>
Math::Vec3d NearestInConvex(const std::size_t count, const VertexAt& vertex, const Math::Vec3d& point) {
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

// The floor a point stands on, of those it is shown: the nearest sideways, then in height, then the lowest index.
class Standing final {
public:
    Standing(const NavMesh& mesh, const Math::Vec3d& point) : mesh_(mesh), point_(point), height_(point.y) {}

    void Consider(const std::uint32_t floor) {
        const std::span<const std::uint32_t> vertices = mesh_.Floor(floor);
        const Math::Vec3d on = NearestInConvex(
            vertices.size(), [&](const std::size_t i) -> const Math::Vec3d& { return mesh_.Vertex(vertices[i]); }, point_);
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
    const std::span<const NavMesh::Edge> edges = mesh.Edges(polygon);
    return NearestInConvex(
        edges.size(), [&](const std::size_t i) -> const Math::Vec3d& { return mesh.Vertex(edges[i].vertex); }, point);
}

// on: a point of the polygon; height: which of the floors that meet there.
Math::Vec3d OnFloorUnder(const NavMesh& mesh, const std::uint32_t polygon, const Math::Vec3d& on, const double height) {
    Standing standing(mesh, {on.x, height, on.z});
    for (const std::uint32_t floor : mesh.FloorsUnder(polygon)) standing.Consider(floor);
    return standing.Point();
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
        // The polygon that has each directed side; its neighbour has the side the other way round.
        std::unordered_map<std::uint64_t, std::uint32_t> polygonOf;
        const auto side = [](const std::uint32_t from, const std::uint32_t to) { return (std::uint64_t{from} << 32U) | to; };
        for (const NavPolygon& polygon : tile.polygons) {
            const auto index = static_cast<std::uint32_t>(mesh.PolygonCount());
            for (std::size_t i = 0; i < polygon.size(); ++i) {
                polygonOf.emplace(side(polygon[i], polygon[(i + 1) % polygon.size()]), index);
                mesh.edges_.push_back({firstVertex + polygon[i], kNoPolygon});
            }
            mesh.firstEdge_.push_back(static_cast<std::uint32_t>(mesh.edges_.size()));
        }
        std::size_t edge = mesh.edges_.size();
        for (const NavPolygon& polygon : tile.polygons) edge -= polygon.size();
        for (const NavPolygon& polygon : tile.polygons) {
            for (std::size_t i = 0; i < polygon.size(); ++i, ++edge) {
                const auto across = polygonOf.find(side(polygon[(i + 1) % polygon.size()], polygon[i]));
                if (across != polygonOf.end()) mesh.edges_[edge].neighbour = across->second;
            }
        }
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
    // Of all the polygons that meet in a vertex, so that a path turning there gives the same point whichever it goes over.
    std::vector<Standing> standing;
    standing.reserve(mesh.vertices_.size());
    for (const Math::Vec3d& vertex : mesh.vertices_) standing.emplace_back(mesh, vertex);
    for (std::uint32_t polygon = 0; polygon < mesh.PolygonCount(); ++polygon) {
        for (const Edge& edge : mesh.Edges(polygon)) {
            for (const std::uint32_t floor : mesh.FloorsUnder(polygon)) standing[edge.vertex].Consider(floor);
        }
    }
    mesh.onFloor_.reserve(standing.size());
    for (const Standing& at : standing) mesh.onFloor_.push_back(at.Point());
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
    for (std::uint32_t polygon = 0; polygon < mesh.PolygonCount(); ++polygon) {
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
