#include "engine/navigation/NavMesh.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <utility>

#include "Surface.hpp"
#include "engine/base/Assert.hpp"

namespace GYO::Engine::Navigation {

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

Math::Vec3d NearestInPolygon(const NavMesh& mesh, const std::uint32_t polygon, const Math::Vec3d& point) {
    const std::span<const NavMesh::Edge> edges = mesh.Edges(polygon);
    const Math::Vec3d& apex = mesh.Vertex(edges[0].vertex);
    // Over the polygon: the height of the fan's triangle there.
    for (std::size_t i = 1; i + 1 < edges.size(); ++i) {
        const Math::Vec3d& b = mesh.Vertex(edges[i].vertex);
        const Math::Vec3d& c = mesh.Vertex(edges[i + 1].vertex);
        const double area = Turn(apex, b, c);
        const double u = Turn(apex, point, c);
        const double v = Turn(apex, b, point);
        if (area > 0.0 && u >= 0.0 && v >= 0.0 && u + v <= area) {
            return {point.x, apex.y + ((b.y - apex.y) * u + (c.y - apex.y) * v) / area, point.z};
        }
    }
    // Beside it: the nearest point of its sides.
    Math::Vec3d nearest{};
    double shortest = 0.0;
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const Math::Vec3d on = NearestOnSegment(mesh.Vertex(edges[i].vertex), mesh.Vertex(edges[(i + 1) % edges.size()].vertex), point);
        const double distance = SidewaysSquared(on, point);
        if (i == 0 || distance < shortest) {
            nearest = on;
            shortest = distance;
        }
    }
    return nearest;
}

std::optional<SurfacePoint> NearestOnSurface(const NavMesh& mesh, const Math::Vec3d& point, const SearchReach reach) {
    const double sideways = static_cast<double>(reach.horizontal) * reach.horizontal;
    std::optional<SurfacePoint> nearest;
    double shortest = 0.0;
    for (std::uint32_t polygon = 0; polygon < mesh.PolygonCount(); ++polygon) {
        const Math::Vec3d on = NearestInPolygon(mesh, polygon, point);
        if (SidewaysSquared(on, point) > sideways || std::abs(on.y - point.y) > reach.vertical) continue;
        const double distance = Math::LengthSquared(on - point);
        if (!nearest || distance < shortest) {
            nearest = SurfacePoint{on, polygon};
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
