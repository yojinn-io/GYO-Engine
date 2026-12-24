#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

#include "Surface.hpp"
#include "engine/base/Assert.hpp"
#include "engine/navigation/NavMesh.hpp"

namespace GYO::Engine::Navigation {

namespace {

// What the search knows of a polygon it has come to.
struct Visit final {
    // Which search wrote this; an older number is no visit.
    std::uint64_t search = 0;
    // Where the best way so far enters, and its length up to there, sideways.
    Math::Vec3d entry{};
    double travelled = 0.0;
    // The length of the way through its entry if the rest were straight, and no less than that of the polygon before it.
    double estimate = 0.0;
    // The polygon before it, and which of that one's sides the way goes through.
    std::uint32_t from = NavMesh::kNoPolygon;
    std::size_t side = 0;
};

// A polygon to look at, by its estimate when it was put in.
struct Open final {
    double estimate = 0.0;
    std::uint32_t polygon = 0;
};

// What the search measures by: a body walks as far sideways whether the floor goes up or not, and the heights of the
// polygons' sides are not the floor's.
double Sideways(const Math::Vec3d& a, const Math::Vec3d& b) { return std::sqrt(Detail::SidewaysSquared(a, b)); }

// The point of a side that makes the way from a point over it to the goal shortest, if the rest were straight. The
// nearest to the point would not do: it counts a slanting way as one along the sides, and other ways then look shorter.
Math::Vec3d EntryOn(const Math::Vec3d& left, const Math::Vec3d& right, const Math::Vec3d& from, const Math::Vec3d& goal) {
    const double fromLine = std::abs(Detail::Turn(left, right, from));
    const double goalLine = std::abs(Detail::Turn(left, right, goal));
    // Both on the side's own line: over the side's point nearest to where it is, as any between the two is as short.
    if (!(fromLine + goalLine > 0.0)) return Detail::NearestOnSegment(left, right, from);
    // With the goal turned about the side's line to the other side of it, the shortest is where a straight line crosses.
    const double dx = right.x - left.x;
    const double dz = right.z - left.z;
    const auto along = [&](const Math::Vec3d& at) { return ((at.x - left.x) * dx + (at.z - left.z) * dz) / (dx * dx + dz * dz); };
    const double t = along(from) + (along(goal) - along(from)) * (fromLine / (fromLine + goalLine));
    return left + (right - left) * std::clamp(t, 0.0, 1.0);
}

// For the heap: the shortest estimate first, then the lowest polygon, so ties do not depend on the order of arrival.
bool Later(const Open& a, const Open& b) {
    return a.estimate != b.estimate ? a.estimate > b.estimate : a.polygon > b.polygon;
}

// The two ends of a side, on the floor, as whoever walks out of the polygon through it sees them.
struct Portal final {
    Math::Vec3d left{};
    Math::Vec3d right{};
};

Portal PortalOf(const NavMesh& mesh, const std::uint32_t polygon, const std::size_t side) {
    const auto edges = mesh.Edges(polygon);
    // Counter-clockwise, so the side runs from the walker's right to the left.
    return {mesh.OnFloor(edges[(side + 1) % edges.size()].vertex), mesh.OnFloor(edges[side].vertex)};
}

bool Same(const Math::Vec3d& a, const Math::Vec3d& b) { return a.x == b.x && a.z == b.z; }

// The funnel: the shortest way from start to goal inside the corridor. Turns are appended to points.
void Straighten(const Math::Vec3d& start, const Math::Vec3d& goal, const std::vector<Portal>& portals,
                std::vector<Math::Vec3d>& points) {
    points.push_back(start);
    Math::Vec3d apex = start;
    Portal funnel{start, start};
    std::size_t leftAt = 0;
    std::size_t rightAt = 0;
    const auto portal = [&](const std::size_t i) { return i < portals.size() ? portals[i] : Portal{goal, goal}; };
    // Turns at a corner and starts again from the portal after it.
    const auto turn = [&](const Math::Vec3d& corner, const std::size_t at, std::size_t& i) {
        points.push_back(corner);
        apex = corner;
        funnel = {corner, corner};
        leftAt = rightAt = i = at;
    };
    for (std::size_t i = 0; i <= portals.size(); ++i) {
        const Portal next = portal(i);
        // Standing on the first side is being through it: its ends lie both ways from there, which is no funnel.
        if (i == 0 && !portals.empty() &&
            Detail::SidewaysSquared(Detail::NearestOnSegment(next.left, next.right, start), start) < Detail::kOnSide) continue;
        if (Detail::Turn(apex, funnel.right, next.right) >= 0.0) {
            if (Same(apex, funnel.right) || Detail::Turn(apex, funnel.left, next.right) < 0.0) {
                funnel.right = next.right;
                rightAt = i;
            } else {
                turn(Math::Vec3d(funnel.left), leftAt, i);
                continue;
            }
        }
        if (Detail::Turn(apex, funnel.left, next.left) <= 0.0) {
            if (Same(apex, funnel.left) || Detail::Turn(apex, funnel.right, next.left) > 0.0) {
                funnel.left = next.left;
                leftAt = i;
            } else {
                turn(Math::Vec3d(funnel.right), rightAt, i);
                continue;
            }
        }
    }
    points.push_back(goal);
}

} // namespace

struct PathSearch::Memory final {
    std::uint64_t search = 0;
    std::vector<Visit> visits;
    std::vector<Open> open;
    // The polygons looked at, in that order.
    std::vector<std::uint32_t> lookedAt;
    std::vector<Portal> portals;
    std::vector<Math::Vec3d> points;
};

PathSearch::PathSearch() : memory_(std::make_unique<Memory>()) {}
PathSearch::~PathSearch() = default;
PathSearch::PathSearch(PathSearch&&) noexcept = default;
PathSearch& PathSearch::operator=(PathSearch&&) noexcept = default;

NavigationResult<Path> FindPath(const NavMesh& mesh, PathSearch& search, const Math::Vec3 start, const Math::Vec3 goal,
                                const PathOptions& options) {
    const Math::Vec3d from = Math::ToVec3d(start);
    const Math::Vec3d to = Math::ToVec3d(goal);
    if (auto invalid = Detail::CheckPoint(from, "start")) return Base::Err(std::move(*invalid));
    if (auto invalid = Detail::CheckPoint(to, "goal")) return Base::Err(std::move(*invalid));
    if (auto invalid = Detail::CheckReach(options.reach)) return Base::Err(std::move(*invalid));
    const auto first = Detail::NearestOnSurface(mesh, from, options.reach);
    if (!first) {
        return Base::Err(NavigationError::Make(NavigationErrorCode::StartNotWalkable, "no walkable point within reach of the start"));
    }
    const auto last = Detail::NearestOnSurface(mesh, to, options.reach);
    if (!last) {
        return Base::Err(NavigationError::Make(NavigationErrorCode::GoalNotWalkable, "no walkable point within reach of the goal"));
    }

    GYO_ASSERT(search.memory_ != nullptr);  // moved from
    PathSearch::Memory& memory = *search.memory_;
    ++memory.search;
    if (memory.visits.size() < mesh.PolygonCount()) memory.visits.resize(mesh.PolygonCount());
    memory.open.clear();
    memory.lookedAt.clear();
    // Of two ways to a polygon the better has the shorter estimate, not the shorter way so far: they enter it at different
    // points, and the one nearer to the start can be farther from the goal. As an estimate never falls along a way,
    // rounding or not, no way comes back to a polygon it went through, and none is looked at twice.
    const auto come = [&](const std::uint32_t polygon, const Math::Vec3d& entry, const double travelled, const double before,
                          const std::uint32_t by, const std::size_t side) {
        const double estimate = std::max(before, travelled + Sideways(entry, last->position));
        Visit& visit = memory.visits[polygon];
        if (visit.search == memory.search && !(estimate < visit.estimate)) return;
        visit = {memory.search, entry, travelled, estimate, by, side};
        memory.open.push_back({estimate, polygon});
        std::push_heap(memory.open.begin(), memory.open.end(), Later);
    };

    PathEnd end = PathEnd::NearestReachable;
    come(first->polygon, first->position, 0.0, 0.0, NavMesh::kNoPolygon, 0);
    while (!memory.open.empty()) {
        std::pop_heap(memory.open.begin(), memory.open.end(), Later);
        const Open best = memory.open.back();
        memory.open.pop_back();
        // A better way came to it after this was put in.
        if (best.estimate != memory.visits[best.polygon].estimate) continue;
        if (best.polygon == last->polygon) {
            end = PathEnd::Goal;
            break;
        }
        if (options.maxPolygons != 0 && memory.lookedAt.size() == options.maxPolygons) {
            end = PathEnd::SearchLimit;
            break;
        }
        memory.lookedAt.push_back(best.polygon);
        const Math::Vec3d entry = memory.visits[best.polygon].entry;
        const double travelled = memory.visits[best.polygon].travelled;
        const auto edges = mesh.Edges(best.polygon);
        for (std::size_t i = 0; i < edges.size(); ++i) {
            if (edges[i].neighbour == NavMesh::kNoPolygon) continue;
            const Math::Vec3d through = EntryOn(mesh.Vertex(edges[i].vertex), mesh.Vertex(edges[(i + 1) % edges.size()].vertex),
                                                entry, last->position);
            come(edges[i].neighbour, through, travelled + Sideways(entry, through), best.estimate, best.polygon, i);
        }
    }

    Detail::SurfacePoint finish = *last;
    if (end != PathEnd::Goal) {
        double shortest = std::numeric_limits<double>::infinity();
        for (const std::uint32_t polygon : memory.lookedAt) {
            const Detail::SurfacePoint on = Detail::NearestInPolygon(mesh, polygon, last->position);
            const double distance = Math::LengthSquared(on.position - last->position);
            if (distance < shortest) {
                finish = on;
                shortest = distance;
            }
        }
    }

    memory.portals.clear();
    for (std::uint32_t polygon = finish.polygon; memory.visits[polygon].from != NavMesh::kNoPolygon;
         polygon = memory.visits[polygon].from) {
        memory.portals.push_back(PortalOf(mesh, memory.visits[polygon].from, memory.visits[polygon].side));
    }
    std::reverse(memory.portals.begin(), memory.portals.end());
    memory.points.clear();
    Straighten(first->position, finish.position, memory.portals, memory.points);

    // The funnel may turn at a portal's end it stands on, or at the goal itself. The start and the end stay: they are on
    // the floors that were asked for, a turn on the one nearest to its vertex.
    std::vector<Math::Vec3d>& points = memory.points;
    const Math::Vec3d finishing = points.back();
    points.erase(std::unique(points.begin(), points.end(), Same), points.end());
    if (points.size() > 1) points.back() = finishing;

    Path path;
    path.end = end;
    double length = 0.0;
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (i > 0) length += Math::Length(points[i] - points[i - 1]);
        path.points.push_back(Math::ToVec3(points[i]));
    }
    path.length = static_cast<float>(length);
    return path;
}

} // namespace GYO::Engine::Navigation
