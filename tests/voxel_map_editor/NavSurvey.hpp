#pragma once

#include "doctest/doctest.h"

#include "voxel_map_editor/NavBake.hpp"

#include "engine/math/geometry/Aabb.hpp"
#include "engine/navigation/NavMesh.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/physics_3d/Shapes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// Judging a baked surface against the solids it was baked from, computed here again from the boxes themselves in metres
// (no cells, no Recast), and against physics_3d.
namespace voxel_map_editor::test {

namespace Math = GYO::Engine::Math;
namespace Nav = GYO::Engine::Navigation;
namespace Physics = GYO::Engine::Physics3d;

// Closer than this in height is the same height.
inline constexpr float kSameHeight = 1e-3F;

inline bool OnSurface(const Nav::NavMesh& mesh, const double x, const double floor, const double z) {
    const Math::Vec3 at{static_cast<float>(x), static_cast<float>(floor), static_cast<float>(z)};
    return Nav::NearestPoint(mesh, at, {0.0F, kSameHeight}).value().has_value();
}

// The source's solids, and what they say of a place by themselves.
class Solids final {
public:
    explicit Solids(const NavSource& source) : height_(source.body.height), step_(source.body.maxStep) {
        for (const Math::Aabbd& box : source.solids) {
            for (int z = Square(box.minimum.z - kFarthest); z <= Square(box.maximum.z + kFarthest); ++z) {
                for (int x = Square(box.minimum.x - kFarthest); x <= Square(box.maximum.x + kFarthest); ++x) near_[{x, z}].push_back(box);
            }
        }
    }

    // The floors at a point: tops of boxes over it (sides included) with no box on them, from the lowest. On a side there
    // are the floors of both, since a box is on what is strictly under it only.
    [[nodiscard]] std::vector<double> FloorsAt(const double x, const double z) const {
        const std::vector<Math::Aabbd>& boxes = Near(x, z);
        std::vector<double> floors;
        for (const Math::Aabbd& box : boxes) {
            if (!(box.minimum.x <= x && x <= box.maximum.x && box.minimum.z <= z && z <= box.maximum.z)) continue;
            const double floor = box.maximum.y;
            const bool buried = std::any_of(boxes.begin(), boxes.end(), [&](const Math::Aabbd& other) {
                return other.minimum.y <= floor && floor < other.maximum.y && other.minimum.x < x && x < other.maximum.x &&
                       other.minimum.z < z && z < other.maximum.z;
            });
            if (!buried) floors.push_back(floor);
        }
        std::sort(floors.begin(), floors.end());
        floors.erase(std::unique(floors.begin(), floors.end()), floors.end());
        return floors;
    }

    // The lowest underside over a floor.
    [[nodiscard]] double CeilingAt(const double x, const double floor, const double z) const {
        double ceiling = std::numeric_limits<double>::infinity();
        for (const Math::Aabbd& box : Near(x, z)) {
            const bool over = box.minimum.x < x && x < box.maximum.x && box.minimum.z < z && z < box.maximum.z;
            if (over && box.minimum.y >= floor) ceiling = std::min(ceiling, box.minimum.y);
        }
        return ceiling;
    }

    // Whether a cylinder of this radius (at most kFarthest) standing at feet, from one step above them to the body's height,
    // is inside a solid.
    [[nodiscard]] bool Touches(const Math::Vec3d& feet, const double radius) const {
        constexpr double kTouch = 1e-6;
        const std::vector<Math::Aabbd>& boxes = Near(feet.x, feet.z);
        return std::any_of(boxes.begin(), boxes.end(), [&](const Math::Aabbd& box) {
            if (box.minimum.y >= feet.y + height_ - kTouch || box.maximum.y <= feet.y + step_ + kTouch) return false;
            const double x = feet.x - std::clamp(feet.x, box.minimum.x, box.maximum.x);
            const double z = feet.z - std::clamp(feet.z, box.minimum.z, box.maximum.z);
            return std::sqrt(x * x + z * z) < radius - kTouch;
        });
    }

private:
    static constexpr double kFarthest = 1.0;

    [[nodiscard]] static int Square(const double at) { return static_cast<int>(std::floor(at)); }
    [[nodiscard]] const std::vector<Math::Aabbd>& Near(const double x, const double z) const {
        static const std::vector<Math::Aabbd> kNone;
        const auto found = near_.find({Square(x), Square(z)});
        return found == near_.end() ? kNone : found->second;
    }

    // By square metre, the boxes no farther from it than kFarthest: a map has thousands.
    std::map<std::pair<int, int>, std::vector<Math::Aabbd>> near_;
    double height_;
    double step_;
};

// The floors of cells that the surface gives, each at the solids' own height, and which of them a body gets to from which.
class SurfaceCells final {
public:
    static constexpr int kNone = -1;

    struct Cell final {
        int x = 0;
        int z = 0;
        double floor = 0.0;
        double ceiling = 0.0;
        // Towards larger x, larger z, smaller x, smaller z.
        std::array<int, 4> beside{kNone, kNone, kNone, kNone};
        // Cells with the same number are joined.
        int part = kNone;
    };

    SurfaceCells(const NavSource& source, const Solids& solids, const Nav::NavMesh& mesh) : size_(source.voxel.size) {
        double low[2]{std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity()};
        double high[2]{-low[0], -low[1]};
        for (const Math::Aabbd& box : source.solids) {
            low[0] = std::min(low[0], box.minimum.x);
            low[1] = std::min(low[1], box.minimum.z);
            high[0] = std::max(high[0], box.maximum.x);
            high[1] = std::max(high[1], box.maximum.z);
        }
        minimumX_ = CellOf(low[0]);
        minimumZ_ = CellOf(low[1]);
        width_ = static_cast<int>(std::ceil(high[0] / size_)) - minimumX_;
        depth_ = static_cast<int>(std::ceil(high[1] / size_)) - minimumZ_;
        for (int z = minimumZ_; z < minimumZ_ + depth_; ++z) {
            for (int x = minimumX_; x < minimumX_ + width_; ++x) {
                first_.push_back(static_cast<int>(cells_.size()));
                for (const double floor : solids.FloorsAt(Middle(x), Middle(z))) {
                    if (OnSurface(mesh, Middle(x), floor, Middle(z))) cells_.push_back({x, z, floor, solids.CeilingAt(Middle(x), floor, Middle(z))});
                }
            }
        }
        first_.push_back(static_cast<int>(cells_.size()));
        for (Cell& cell : cells_) {
            for (std::size_t way = 0; way < 4; ++way) {
                for (const int other : At(cell.x + kWays[way].x, cell.z + kWays[way].y)) {
                    const Cell& to = cells_[static_cast<std::size_t>(other)];
                    const bool room = std::min(cell.ceiling, to.ceiling) - std::max(cell.floor, to.floor) >= source.body.height - 1e-6;
                    if (room && std::abs(cell.floor - to.floor) <= source.body.maxStep + 1e-6) cell.beside[way] = other;
                }
            }
        }
        int parts = 0;
        for (std::size_t i = 0; i < cells_.size(); ++i) {
            if (cells_[i].part != kNone) continue;
            std::vector<int> open{static_cast<int>(i)};
            cells_[i].part = parts;
            while (!open.empty()) {
                const Cell from = cells_[static_cast<std::size_t>(open.back())];
                open.pop_back();
                for (const int other : from.beside) {
                    if (other == kNone || cells_[static_cast<std::size_t>(other)].part != kNone) continue;
                    cells_[static_cast<std::size_t>(other)].part = parts;
                    open.push_back(other);
                }
            }
            ++parts;
        }
    }

    [[nodiscard]] const std::vector<Cell>& All() const noexcept { return cells_; }
    [[nodiscard]] double Size() const noexcept { return size_; }
    [[nodiscard]] int MinimumX() const noexcept { return minimumX_; }
    [[nodiscard]] int MinimumZ() const noexcept { return minimumZ_; }
    [[nodiscard]] int Width() const noexcept { return width_; }
    [[nodiscard]] int Depth() const noexcept { return depth_; }
    [[nodiscard]] int CellOf(const double at) const { return static_cast<int>(std::floor(at / size_)); }
    [[nodiscard]] double Middle(const int cell) const { return (cell + 0.5) * size_; }
    [[nodiscard]] Math::Vec3 PointOf(const Cell& cell) const {
        return {static_cast<float>(Middle(cell.x)), static_cast<float>(cell.floor), static_cast<float>(Middle(cell.z))};
    }

    // Those of a column, by index in All().
    [[nodiscard]] std::vector<int> At(const int x, const int z) const {
        std::vector<int> cells;
        if (x < minimumX_ || x >= minimumX_ + width_ || z < minimumZ_ || z >= minimumZ_ + depth_) return cells;
        const auto column = static_cast<std::size_t>((z - minimumZ_) * width_ + (x - minimumX_));
        for (int i = first_[column]; i < first_[column + 1]; ++i) cells.push_back(i);
        return cells;
    }
    // The one whose middle this is.
    [[nodiscard]] int IndexOf(const Math::Vec3 point) const {
        for (const int cell : At(CellOf(point.x), CellOf(point.z))) {
            if (std::abs(cells_[static_cast<std::size_t>(cell)].floor - point.y) <= kSameHeight) return cell;
        }
        FAIL("not a cell of the surface");
        return kNone;
    }
    [[nodiscard]] bool Joined(const Math::Vec3 a, const Math::Vec3 b) const {
        return cells_[static_cast<std::size_t>(IndexOf(a))].part == cells_[static_cast<std::size_t>(IndexOf(b))].part;
    }

    // One cell on, sideways or diagonally: a diagonal goes over both cells beside it.
    [[nodiscard]] int Step(const int from, const int dx, const int dz) const {
        const auto straight = [this](const int cell, const int x, const int z) {
            for (std::size_t way = 0; way < 4 && cell != kNone; ++way) {
                if (kWays[way].x == x && kWays[way].y == z) return cells_[static_cast<std::size_t>(cell)].beside[way];
            }
            return kNone;
        };
        if (dx == 0 || dz == 0) return straight(from, dx, dz);
        const int to = straight(straight(from, dx, 0), 0, dz);
        return to == straight(straight(from, 0, dz), dx, 0) ? to : kNone;
    }

private:
    static constexpr std::array<Math::Vec2i, 4> kWays{Math::Vec2i{1, 0}, Math::Vec2i{0, 1}, Math::Vec2i{-1, 0}, Math::Vec2i{0, -1}};

    double size_;
    int minimumX_ = 0;
    int minimumZ_ = 0;
    int width_ = 0;
    int depth_ = 0;
    std::vector<Cell> cells_;
    // Column c has cells_[first_[c]] up to cells_[first_[c + 1]].
    std::vector<int> first_;
};

struct BakedSurface final {
    NavSource source;
    BakedNav baked;
    std::vector<Nav::NavTileDocument> tiles;
    Nav::NavMesh mesh;
    Solids solids;
    SurfaceCells cells;
};

inline BakedSurface BakeSurface(NavSource source) {
    auto baked = BakeNav(source);
    REQUIRE_MESSAGE(baked.has_value(), (baked ? std::string() : GYO::Engine::Base::Describe(baked.error())));
    const auto index = Nav::ParseNavMesh(baked->index);
    REQUIRE(index.has_value());
    std::vector<Nav::NavTileDocument> tiles;
    for (const BakedTile& written : baked->tiles) {
        auto tile = Nav::ParseNavTile(written.text);
        REQUIRE(tile.has_value());
        tiles.push_back(std::move(*tile));
    }
    std::vector<const Nav::NavTileDocument*> documents;
    for (const Nav::NavTileDocument& tile : tiles) documents.push_back(&tile);
    auto mesh = Nav::NavMesh::Build(*index, documents);
    REQUIRE(mesh.has_value());
    Solids solids(source);
    SurfaceCells cells(source, solids, *mesh);
    return {std::move(source), std::move(*baked), std::move(tiles), std::move(*mesh), std::move(solids), std::move(cells)};
}

// The body the game's human is, on cells of an eighth of a metre.
inline NavSource HumanSource(std::vector<Math::Aabbd> solids) {
    return {std::move(solids), {0.125, 0.0625}, {"human", 0.25F, 1.8F, 0.5F}, {}, std::string(64, 'a'), std::string(64, 'b')};
}

struct Agreement final {
    // Cells on the surface, with the solids' floor as its height.
    std::size_t walkable = 0;
    // The same counted from the polygons' area alone: more than walkable when there is a cell with another height.
    double area = 0.0;
    // On the surface, where a body somewhere in the cell is inside a solid or over a drop.
    std::size_t unsafe = 0;
    // Not on the surface, with nothing within the radius and a cell's diagonal that could be why.
    std::size_t unexplained = 0;
};

// Every floor of every cell, the surface's answer against the boxes'.
inline Agreement CompareWithSolids(const BakedSurface& surface) {
    const SurfaceCells& cells = surface.cells;
    const Solids& solids = surface.solids;
    const double size = cells.Size();
    const double radius = surface.source.body.radius;
    const double step = surface.source.body.maxStep;
    const double height = surface.source.body.height;
    // The floors a body gets to from one over a place beside it: within a step, with room for the body between them.
    const auto onTo = [&](const double x, const double z, const double floor, const double ceiling) {
        std::vector<double> floors = solids.FloorsAt(x, z);
        std::erase_if(floors, [&](const double other) {
            return std::abs(other - floor) > step + 1e-6 || std::min(ceiling, solids.CeilingAt(x, other, z)) - std::max(floor, other) < height - 1e-6;
        });
        return floors;
    };
    // Whether going from cell to cell no farther than this from a floor one comes to an edge: a side one cannot go on over.
    // It need not be an edge of the floor itself: between a step up and a step down beside each other is one of two steps.
    const auto nearEdge = [&](const Math::Vec3d& from, const double farthest) {
        std::set<std::tuple<int, int, double>> seen{{0, 0, from.y}};
        std::vector<std::tuple<int, int, double>> open{{0, 0, from.y}};
        while (!open.empty()) {
            const auto [dx, dz, floor] = open.back();
            open.pop_back();
            const double ceiling = solids.CeilingAt(from.x + dx * size, floor, from.z + dz * size);
            for (const auto& [wayX, wayZ] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                const int x = dx + wayX;
                const int z = dz + wayZ;
                const auto floors = onTo(from.x + x * size, from.z + z * size, floor, ceiling);
                if (floors.empty()) return true;
                if (std::hypot(x, z) * size > farthest) continue;
                for (const double other : floors) {
                    if (seen.insert({x, z, other}).second) open.push_back({x, z, other});
                }
            }
        }
        return false;
    };
    Agreement agreement;
    agreement.walkable = cells.All().size();
    for (const Nav::NavTileDocument& tile : surface.tiles) {
        for (const Nav::NavPolygon& polygon : tile.polygons) {
            const auto corner = [&](const std::size_t i) { return tile.vertices[polygon[i]] - tile.vertices[polygon[0]]; };
            for (std::size_t i = 1; i + 1 < polygon.size(); ++i) {
                agreement.area += 0.5 * (1.0 * corner(i).x * corner(i + 1).z - 1.0 * corner(i).z * corner(i + 1).x);
            }
        }
    }
    for (int cellZ = cells.MinimumZ(); cellZ < cells.MinimumZ() + cells.Depth(); ++cellZ) {
        for (int cellX = cells.MinimumX(); cellX < cells.MinimumX() + cells.Width(); ++cellX) {
            const double x = cells.Middle(cellX);
            const double z = cells.Middle(cellZ);
            const std::vector<int> on = cells.At(cellX, cellZ);
            for (const double floor : solids.FloorsAt(x, z)) {
                if (std::any_of(on.begin(), on.end(), [&](const int cell) { return cells.All()[static_cast<std::size_t>(cell)].floor == floor; })) {
                    bool safe = true;
                    for (const double cornerX : {x, cellX * size, (cellX + 1) * size}) {
                        for (const double cornerZ : {z, cellZ * size, (cellZ + 1) * size}) {
                            safe = safe && !solids.Touches({cornerX, floor, cornerZ}, radius);
                        }
                    }
                    for (const Math::Vec3d& way : {Math::Vec3d{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}}) {
                        safe = safe && !onTo(x + way.x * radius, z + way.z * radius, floor, solids.CeilingAt(x, floor, z)).empty();
                    }
                    if (!safe) ++agreement.unsafe;
                    continue;
                }
                // Too low to stand up in.
                if (solids.Touches({x, floor, z}, 0.001)) continue;
                // An edge is where one cannot go on to the next cell, whose middle is a cell farther.
                const bool explained = solids.Touches({x, floor, z}, radius + 1.5 * size) || nearEdge({x, floor, z}, radius + 0.5 * size);
                if (!explained) ++agreement.unexplained;
            }
        }
    }
    return agreement;
}

// Points on the surface, the same for the same seed: a cell's middle at its floor's height.
class SurfacePoints final {
public:
    SurfacePoints(const BakedSurface& surface, const std::uint64_t seed) : state_(seed) {
        for (const SurfaceCells::Cell& cell : surface.cells.All()) points_.push_back(surface.cells.PointOf(cell));
        REQUIRE_FALSE(points_.empty());
    }
    Math::Vec3 Next() {
        state_ = state_ * 6364136223846793005ULL + 1442695040888963407ULL;
        return points_[(state_ >> 33U) % points_.size()];
    }

private:
    std::vector<Math::Vec3> points_;
    std::uint64_t state_;
};

// The floors the surface has at a point: those of the cells that touch it (up to four) and are on the surface. Where a
// path runs along the side of a step the lower floor can end earlier than the higher one, so the solids alone do not
// say what the body stands on.
inline std::vector<double> SurfaceFloorsAt(const BakedSurface& surface, const double x, const double z) {
    constexpr double kBeside = 1e-5;
    const SurfaceCells& cells = surface.cells;
    std::vector<double> floors;
    for (const double atX : {x - kBeside, x + kBeside}) {
        for (const double atZ : {z - kBeside, z + kBeside}) {
            for (const int cell : cells.At(cells.CellOf(atX), cells.CellOf(atZ))) floors.push_back(cells.All()[static_cast<std::size_t>(cell)].floor);
        }
    }
    return floors;
}

struct Followed final {
    // How deep the body was in a solid at worst (0 for never), or infinity when the surface had no floor to go on to.
    double deepest = 0.0;
    // How far a point of the path was in height at worst: from the nearest floor there, and from where the body stood.
    double offFloor = 0.0;
    double offFeet = 0.0;
};

// Moves the body, a capsule lifted by one step, along a path over the surface's floors.
inline Followed Follow(const BakedSurface& surface, const Physics::BoxSet& solids, const Nav::Path& path) {
    const NavSource& source = surface.source;
    const float radius = source.body.radius;
    const float low = source.body.maxStep + radius;
    const float high = std::max(low, source.body.height - radius);
    const Physics::Capsule body{{0, low, 0}, {0, high, 0}, radius};
    Followed followed;
    double feet = path.points.front().y;
    for (const Math::Vec3& point : path.points) {
        double nearest = std::numeric_limits<double>::infinity();
        for (const double floor : SurfaceFloorsAt(surface, point.x, point.z)) nearest = std::min(nearest, std::abs(floor - point.y));
        followed.offFloor = std::max(followed.offFloor, nearest);
    }
    for (std::size_t i = 0; i + 1 < path.points.size(); ++i) {
        const Math::Vec3 from = path.points[i];
        const Math::Vec3 along = path.points[i + 1] - from;
        const int samples = 1 + static_cast<int>(std::hypot(along.x, along.z) / 0.03F);
        for (int sample = 0; sample <= samples; ++sample) {
            const Math::Vec3 at = from + along * (static_cast<float>(sample) / static_cast<float>(samples));
            double next = -std::numeric_limits<double>::infinity();
            for (const double floor : SurfaceFloorsAt(surface, at.x, at.z)) {
                if (std::abs(floor - feet) > source.body.maxStep + 1e-6) continue;
                next = std::max(next, floor);
                const auto contact = Physics::FindDeepestBoxContact(body, {{at.x, static_cast<float>(floor), at.z}, {}}, solids, {}, 0.0F);
                REQUIRE(contact.has_value());
                if (*contact) followed.deepest = std::max(followed.deepest, -static_cast<double>((*contact)->contact.distance));
            }
            if (!std::isfinite(next)) {
                followed.deepest = std::numeric_limits<double>::infinity();
                return followed;
            }
            feet = next;
        }
        followed.offFeet = std::max(followed.offFeet, std::abs(feet - path.points[i + 1].y));
    }
    return followed;
}

inline Physics::BoxSet BoxesOf(const NavSource& source) {
    std::vector<Math::Aabb> boxes;
    for (const Math::Aabbd& box : source.solids) boxes.push_back({Math::ToVec3(box.minimum), Math::ToVec3(box.maximum)});
    auto set = Physics::BoxSet::Build(boxes);
    REQUIRE(set.has_value());
    return std::move(*set);
}

// Sideways.
inline double LengthOf(const Nav::Path& path) {
    double length = 0.0;
    for (std::size_t i = 0; i + 1 < path.points.size(); ++i) {
        length += std::hypot(path.points[i + 1].x - path.points[i].x, path.points[i + 1].z - path.points[i].z);
    }
    return length;
}

// The length a path is measured against, sideways: the shortest way from cell to cell (eight directions), then
// straightened wherever one of its points sees a later one. The points are middles of cells that are joined.
inline double BaselineLength(const SurfaceCells& cells, const Math::Vec3 start, const Math::Vec3 goal) {
    const auto at = [](const int cell) { return static_cast<std::size_t>(cell); };
    const int first = cells.IndexOf(start);
    const int last = cells.IndexOf(goal);
    std::vector<double> travelled(cells.All().size(), std::numeric_limits<double>::infinity());
    std::vector<int> from(cells.All().size(), SurfaceCells::kNone);
    using Entry = std::pair<double, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    travelled[at(first)] = 0.0;
    queue.push({0.0, first});
    while (!queue.empty() && queue.top().second != last) {
        const auto [distance, cell] = queue.top();
        queue.pop();
        if (distance > travelled[at(cell)]) continue;
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int beside = dx == 0 && dz == 0 ? SurfaceCells::kNone : cells.Step(cell, dx, dz);
                if (beside == SurfaceCells::kNone) continue;
                const double through = distance + std::hypot(dx, dz) * cells.Size();
                if (through >= travelled[at(beside)]) continue;
                travelled[at(beside)] = through;
                from[at(beside)] = cell;
                queue.push({through, beside});
            }
        }
    }
    REQUIRE(std::isfinite(travelled[at(last)]));
    std::vector<int> way;
    for (int cell = last; cell != SurfaceCells::kNone; cell = from[at(cell)]) way.push_back(cell);

    // Whether the straight line from one middle to the other stays on the surface, from floor to floor.
    const auto sees = [&](const int a, const int b) {
        const SurfaceCells::Cell& begin = cells.All()[at(a)];
        const int dx = cells.All()[at(b)].x - begin.x;
        const int dz = cells.All()[at(b)].z - begin.z;
        const int samples = 8 * std::max(std::abs(dx), std::abs(dz));
        int cell = a;
        for (int i = 1; i <= samples; ++i) {
            const double t = static_cast<double>(i) / samples;
            const int x = begin.x + static_cast<int>(std::floor(0.5 + dx * t));
            const int z = begin.z + static_cast<int>(std::floor(0.5 + dz * t));
            const SurfaceCells::Cell& here = cells.All()[at(cell)];
            if (x == here.x && z == here.z) continue;
            cell = cells.Step(cell, x - here.x, z - here.z);
            if (cell == SurfaceCells::kNone) return false;
        }
        return cell == b;
    };
    double length = 0.0;
    for (std::size_t i = 0; i + 1 < way.size();) {
        std::size_t next = way.size() - 1;
        while (next > i + 1 && !sees(way[i], way[next])) --next;
        const SurfaceCells::Cell& a = cells.All()[at(way[i])];
        const SurfaceCells::Cell& b = cells.All()[at(way[next])];
        length += std::hypot(b.x - a.x, b.z - a.z) * cells.Size();
        i = next;
    }
    return length;
}

} // namespace voxel_map_editor::test
