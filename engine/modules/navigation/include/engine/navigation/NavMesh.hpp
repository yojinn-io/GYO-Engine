#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/math/linear/Vec3.hpp"
#include "engine/math/linear/Vec3d.hpp"
#include "engine/navigation/NavMeshDocument.hpp"
#include "engine/navigation/NavigationError.hpp"

// Asking a baked walkable surface (docs/architecture/target/v2/navigation.zh-Hant.md): the walkable point nearest to a
// point, and the path from one point to another. Pure functions: the same mesh and question give the same answer.
//
// What the answers do not know: things that are not in the baked map (doors, other bodies) are the caller's, and a
// path's heights are the surface's, so whoever follows it still stands on the ground by its own rules.

namespace GYO::Engine::Navigation {

// A mesh ready to be asked. Immutable, so any number of threads may ask it at once.
class NavMesh final {
public:
    static constexpr std::uint32_t kNoPolygon = 0xFFFFFFFFU;

    // One side of a polygon, from this vertex to the next edge's.
    struct Edge final {
        std::uint32_t vertex = 0;
        // The polygon across the side, or kNoPolygon.
        std::uint32_t neighbour = kNoPolygon;
    };

    // tiles[i] was read for document.tiles[i]. InvalidNavTile when a tile is not the one its entry names (its at or its
    // text's SHA-256).
    [[nodiscard]] static NavigationResult<NavMesh> Build(const NavMeshDocument& document,
                                                         std::span<const NavTileDocument* const> tiles);

    // The body the surface was baked for: ask only for bodies no larger, and move them with this maxStep.
    [[nodiscard]] const NavBody& Body() const noexcept { return body_; }
    // The SHA-256 of the map's text the surface was baked from, for whoever has the map to compare.
    [[nodiscard]] std::string_view MapSha256() const noexcept { return mapSha256_; }

    [[nodiscard]] std::size_t PolygonCount() const noexcept { return firstEdge_.size() - 1; }
    [[nodiscard]] std::span<const Edge> Edges(const std::uint32_t polygon) const noexcept {
        return std::span(edges_).subspan(firstEdge_[polygon], firstEdge_[polygon + 1] - firstEdge_[polygon]);
    }
    // In the world.
    [[nodiscard]] const Math::Vec3d& Vertex(const std::uint32_t vertex) const noexcept { return vertices_[vertex]; }

private:
    NavMesh() = default;

    NavBody body_;
    std::string mapSha256_;
    std::vector<Math::Vec3d> vertices_;
    std::vector<Edge> edges_;
    // One more than the polygons: polygon p has edges_[firstEdge_[p]] up to edges_[firstEdge_[p + 1]].
    std::vector<std::uint32_t> firstEdge_{0};
};

// How far the walkable surface may be from a given point, in world units, sideways and up or down. The default asks
// for a point exactly on the surface, which rounding seldom leaves: give a little sideways, and up and down more than
// Body().maxStep, as a polygon over steps can be further than that from the floor (spec section 3, with numbers).
struct SearchReach final {
    float horizontal = 0.0F;
    float vertical = 0.0F;
};

struct PathOptions final {
    // For the start and the goal.
    SearchReach reach;
    // How many polygons the search may look at before it stops; 0 for no limit.
    std::uint32_t maxPolygons = 0;
};

// Where a path ends.
enum class PathEnd : std::uint8_t {
    // At the goal.
    Goal,
    // The goal cannot be reached: at the point nearest to it that can.
    NearestReachable,
    // maxPolygons was reached first: at the point nearest to the goal among what was looked at.
    SearchLimit,
};

[[nodiscard]] constexpr const char* ToString(const PathEnd end) noexcept {
    switch (end) {
    case PathEnd::Goal: return "Goal";
    case PathEnd::NearestReachable: return "NearestReachable";
    case PathEnd::SearchLimit: return "SearchLimit";
    }
    return "Unknown";
}

struct Path final {
    // The start (on the surface), every turn, and the end, which is left out where it is the start. A body goes straight
    // from each to the next.
    std::vector<Math::Vec3> points;
    // The sum of the straight parts.
    float length = 0.0F;
    PathEnd end = PathEnd::Goal;
};

// The working memory of FindPath, kept between calls so that a search does not allocate it again. It holds no answer; two
// searches at once need one each.
class PathSearch final {
public:
    PathSearch();
    ~PathSearch();
    PathSearch(PathSearch&&) noexcept;
    PathSearch& operator=(PathSearch&&) noexcept;

private:
    friend NavigationResult<Path> FindPath(const NavMesh&, PathSearch&, Math::Vec3, Math::Vec3, const PathOptions&);
    struct Memory;
    std::unique_ptr<Memory> memory_;
};

// The walkable point nearest to point within reach, or nothing. Each polygon offers its point nearest sideways, at the
// surface's height there; the one with the shortest distance wins. InvalidQuery for a coordinate that is not finite or
// a reach that is not finite and 0 or more.
[[nodiscard]] NavigationResult<std::optional<Math::Vec3>> NearestPoint(const NavMesh& mesh, Math::Vec3 point,
                                                                       SearchReach reach);

// The path from start to goal: A* over the polygons, straightened (the funnel). It is short, not proven shortest: the
// search measures through the point of each side nearest to where it entered. A goal that cannot be reached is an answer
// (Path::end), not an error. StartNotWalkable or GoalNotWalkable when there is no walkable point within reach of one,
// InvalidQuery as for NearestPoint.
[[nodiscard]] NavigationResult<Path> FindPath(const NavMesh& mesh, PathSearch& search, Math::Vec3 start, Math::Vec3 goal,
                                              const PathOptions& options);

} // namespace GYO::Engine::Navigation
