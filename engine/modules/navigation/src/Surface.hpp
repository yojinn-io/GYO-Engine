#pragma once

#include <cstdint>
#include <optional>

#include "engine/navigation/NavMesh.hpp"

// The geometry the queries share. Double precision with + - x / sqrt and comparisons only, as physics_3d, so a question
// has the same answer on every platform. "Sideways" is in (x, z); heights follow along.
namespace GYO::Engine::Navigation::Detail {

struct SurfacePoint final {
    // On the floor: what an answer gives.
    Math::Vec3d position{};
    // The same place at the polygon's own height, which a search measures by: over steps it runs straight where the floor
    // goes up and down, as the ways between the polygons' sides do.
    Math::Vec3d onPolygon{};
    std::uint32_t polygon = NavMesh::kNoPolygon;
};

// Twice the signed area of (a, b, c) in (x, z): positive when c is to the left of a to b on a sheet with z up.
[[nodiscard]] inline double Turn(const Math::Vec3d& a, const Math::Vec3d& b, const Math::Vec3d& c) {
    return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
}

[[nodiscard]] inline double SidewaysSquared(const Math::Vec3d& a, const Math::Vec3d& b) {
    return (a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z);
}

// Closer than this to a side is on it: a micrometre, squared.
inline constexpr double kOnSide = 1.0e-12;

// The point of the segment nearest sideways to point, at the segment's height there.
[[nodiscard]] Math::Vec3d NearestOnSegment(const Math::Vec3d& from, const Math::Vec3d& to, const Math::Vec3d& point);

// The point of the polygon nearest sideways to point. Where floors meet there, on the one nearest to point's height; the
// lowest floor where two are as near.
[[nodiscard]] SurfacePoint NearestInPolygon(const NavMesh& mesh, std::uint32_t polygon, const Math::Vec3d& point);

// The nearest of every polygon's within reach; the lowest polygon where two are as near.
[[nodiscard]] std::optional<SurfacePoint> NearestOnSurface(const NavMesh& mesh, const Math::Vec3d& point, SearchReach reach);

// InvalidQuery when what a caller gave cannot be asked about.
[[nodiscard]] std::optional<NavigationError> CheckReach(SearchReach reach);
[[nodiscard]] std::optional<NavigationError> CheckPoint(const Math::Vec3d& point, const char* name);

} // namespace GYO::Engine::Navigation::Detail
