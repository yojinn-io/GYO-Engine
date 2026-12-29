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
// What the answers do not know: things that are not in the baked map (doors, other bodies) are the caller's. The points
// they give are on the floor; between two points of a path the floor can go up and down by steps, so whoever follows it
// still stands on the ground by its own rules.

namespace GYO::Engine::Navigation {

// A mesh ready to be asked. Immutable, so any number of threads may ask it at once.
class NavMesh final {
public:
    static constexpr std::uint32_t kNoPolygon = 0xFFFFFFFFU;

    // A way out of a polygon into another: over a side they share, or over a piece of one where two tiles meet.
    struct Exit final {
        std::uint32_t polygon = kNoPolygon;
        // Its two ends as whoever walks out sees them, in the world, on the floor.
        Math::Vec3d left{};
        Math::Vec3d right{};
    };

    // The rectangle something lies within sideways, in the world.
    struct Extent final {
        double minimumX = 0.0;
        double minimumZ = 0.0;
        double maximumX = 0.0;
        double maximumZ = 0.0;
    };

    // The polygons of one tile, from first up to end.
    struct Tile final {
        std::uint32_t first = 0;
        std::uint32_t end = 0;
        Extent extent;
    };

    // tiles[i] was read for document.tiles[i]. InvalidNavTile when a tile is not the one its entry names (its at or its
    // text's SHA-256), or T9 when a seam does not fit both its tiles: a tile and polygon that are there, a piece along a side
    // of the one and against a side of the other, floors on both sides of it no more than a step apart (StepUnits).
    [[nodiscard]] static NavigationResult<NavMesh> Build(const NavMeshDocument& document,
                                                         std::span<const NavTileDocument* const> tiles);

    // The body the surface was baked for: ask only for bodies no larger, and move them with this maxStep.
    [[nodiscard]] const NavBody& Body() const noexcept { return body_; }
    // The SHA-256 of the map's text the surface was baked from, for whoever has the map to compare.
    [[nodiscard]] std::string_view MapSha256() const noexcept { return mapSha256_; }

    [[nodiscard]] std::size_t PolygonCount() const noexcept { return firstVertex_.size() - 1; }
    [[nodiscard]] std::span<const Tile> Tiles() const noexcept { return tiles_; }
    [[nodiscard]] std::span<const Exit> Exits(const std::uint32_t polygon) const noexcept { return Part(exits_, firstExit_, polygon); }
    [[nodiscard]] std::span<const std::uint32_t> Polygon(const std::uint32_t polygon) const noexcept {
        return Part(polygonVertices_, firstVertex_, polygon);
    }
    // Whether a polygon is near enough to look at: most are not.
    [[nodiscard]] const Extent& ExtentOf(const std::uint32_t polygon) const noexcept { return extents_[polygon]; }
    // In the world.
    [[nodiscard]] const Math::Vec3d& Vertex(const std::uint32_t vertex) const noexcept { return vertices_[vertex]; }
    // The floors under a polygon, and the vertices of a floor.
    [[nodiscard]] std::span<const std::uint32_t> FloorsUnder(const std::uint32_t polygon) const noexcept {
        return Part(floorsUnder_, firstFloorUnder_, polygon);
    }
    [[nodiscard]] std::span<const std::uint32_t> Floor(const std::uint32_t floor) const noexcept {
        return Part(floorVertices_, firstFloorVertex_, floor);
    }

private:
    NavMesh() = default;

    // List i of the lists written one after another in all: from first[i] up to first[i + 1].
    template <class T>
    [[nodiscard]] static std::span<const T> Part(const std::vector<T>& all, const std::vector<std::uint32_t>& first,
                                                 const std::uint32_t i) noexcept {
        return std::span(all).subspan(first[i], first[i + 1] - first[i]);
    }

    NavBody body_;
    std::string mapSha256_;
    std::vector<Math::Vec3d> vertices_;
    std::vector<Tile> tiles_;
    std::vector<std::uint32_t> polygonVertices_;
    std::vector<std::uint32_t> firstVertex_{0};
    std::vector<Extent> extents_;
    std::vector<Exit> exits_;
    std::vector<std::uint32_t> firstExit_{0};
    std::vector<std::uint32_t> floorVertices_;
    std::vector<std::uint32_t> firstFloorVertex_{0};
    std::vector<std::uint32_t> floorsUnder_;
    std::vector<std::uint32_t> firstFloorUnder_{0};
};

// How far the walkable surface may be from a given point, in world units, sideways and up or down. 0 asks for a point
// exactly on the floor, which rounding seldom leaves: give a little of both, and up and down as much as what asks may be
// off the floor under it (Body().maxStep where it is half over a step).
struct SearchReach final {
    float horizontal = 0.0F;
    float vertical = 0.0F;
};

struct PathOptions final {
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
    // The sum of the straight parts, sideways: what a body walks that goes up a step no slower than over the flat.
    float length = 0.0F;
    PathEnd end = PathEnd::Goal;
    // How many polygons the search looked at, which is most of what it cost: for whoever shares a time among many.
    std::uint32_t lookedAt = 0;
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
    friend NavigationResult<Path> FindPath(const NavMesh&, PathSearch&, Math::Vec3, Math::Vec3, SearchReach, const PathOptions&);
    struct Memory;
    std::unique_ptr<Memory> memory_;
};

// The walkable point nearest to point within reach, or nothing. Each polygon offers its point nearest sideways, on the
// floor there (where two floors meet, the one nearer in height), and no other: where that floor is out of reach up or
// down, another floor under the same polygon is not looked for. The one with the shortest distance wins. InvalidQuery
// for a coordinate that is not finite or a reach that is not finite and 0 or more.
[[nodiscard]] NavigationResult<std::optional<Math::Vec3>> NearestPoint(const NavMesh& mesh, Math::Vec3 point,
                                                                       SearchReach reach);

// The path from start to goal: A* over the polygons by their sideways length, straightened (the funnel). It is short, not
// proven shortest: the search goes through one point of each side, where the way to the goal would be shortest. A goal that
// cannot be reached is an answer (Path::end), not an error. StartNotWalkable or GoalNotWalkable when there is no walkable
// point within reach of one, InvalidQuery as for NearestPoint. The reach is for both, and is asked for: how far is far
// enough goes by the body that asks, which this does not know.
[[nodiscard]] NavigationResult<Path> FindPath(const NavMesh& mesh, PathSearch& search, Math::Vec3 start, Math::Vec3 goal,
                                              SearchReach reach, const PathOptions& options = {});

} // namespace GYO::Engine::Navigation
