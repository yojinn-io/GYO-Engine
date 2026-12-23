#pragma once

#include "doctest/doctest.h"

#include "voxel_map_editor/NavBake.hpp"

#include "engine/math/geometry/Aabb.hpp"
#include "engine/navigation/NavMesh.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/physics_3d/Shapes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <queue>
#include <string>
#include <utility>
#include <vector>

// Judging a baked surface against the solids it was baked from, computed here again from the boxes themselves in metres
// (no cells, no Recast), and against physics_3d.
namespace voxel_map_editor::test {

namespace Math = GYO::Engine::Math;
namespace Nav = GYO::Engine::Navigation;
namespace Physics = GYO::Engine::Physics3d;

struct BakedSurface final {
    NavSource source;
    BakedNav baked;
    Nav::NavMesh mesh;
};

inline Nav::NavMesh MeshOf(const BakedNav& baked) {
    const auto index = Nav::ParseNavMesh(baked.index);
    const auto tile = Nav::ParseNavTile(baked.tile);
    REQUIRE(index.has_value());
    REQUIRE(tile.has_value());
    const Nav::NavTileDocument* const tiles[] = {&*tile};
    auto mesh = Nav::NavMesh::Build(*index, tiles);
    REQUIRE(mesh.has_value());
    return std::move(*mesh);
}

inline BakedSurface BakeSurface(NavSource source) {
    auto baked = BakeNav(source);
    REQUIRE_MESSAGE(baked.has_value(), (baked ? std::string() : GYO::Engine::Base::Describe(baked.error())));
    Nav::NavMesh mesh = MeshOf(*baked);
    return {std::move(source), std::move(*baked), std::move(mesh)};
}

// The body the game's human is, on cells of an eighth of a metre.
inline NavSource HumanSource(std::vector<Math::Aabbd> solids) {
    return {std::move(solids), {0.125, 0.0625}, {"human", 0.25F, 1.8F, 0.5F}, {}, std::string(64, 'a'), std::string(64, 'b')};
}

// The floors at a point: tops of boxes over it (sides included) with no box on them, from the lowest. On a side there
// are the floors of both, since a box is on what is strictly under it only.
inline std::vector<double> FloorsAt(const NavSource& source, const double x, const double z) {
    std::vector<double> floors;
    for (const Math::Aabbd& box : source.solids) {
        if (!(box.minimum.x <= x && x <= box.maximum.x && box.minimum.z <= z && z <= box.maximum.z)) continue;
        const double floor = box.maximum.y;
        const bool buried = std::any_of(source.solids.begin(), source.solids.end(), [&](const Math::Aabbd& other) {
            return other.minimum.y <= floor && floor < other.maximum.y && other.minimum.x < x && x < other.maximum.x &&
                   other.minimum.z < z && z < other.maximum.z;
        });
        if (!buried) floors.push_back(floor);
    }
    std::sort(floors.begin(), floors.end());
    floors.erase(std::unique(floors.begin(), floors.end()), floors.end());
    return floors;
}

// Whether a cylinder of this radius standing at feet, from one step above them to its height, is inside a solid.
inline bool Touches(const NavSource& source, const Math::Vec3d& feet, const double radius) {
    constexpr double kTouch = 1e-6;
    return std::any_of(source.solids.begin(), source.solids.end(), [&](const Math::Aabbd& box) {
        if (box.minimum.y >= feet.y + source.body.height - kTouch || box.maximum.y <= feet.y + source.body.maxStep + kTouch) return false;
        const double x = feet.x - std::clamp(feet.x, box.minimum.x, box.maximum.x);
        const double z = feet.z - std::clamp(feet.z, box.minimum.z, box.maximum.z);
        return std::sqrt(x * x + z * z) < radius - kTouch;
    });
}

inline bool OnSurface(const Nav::NavMesh& mesh, const double x, const double floor, const double z) {
    const Math::Vec3 at{static_cast<float>(x), static_cast<float>(floor), static_cast<float>(z)};
    return Nav::NearestPoint(mesh, at, {0.0F, mesh.Body().maxStep}).value().has_value();
}

// The solids' extent in cells.
struct Cells final {
    double size = 0.0;
    int minimumX = 0;
    int maximumX = 0;
    int minimumZ = 0;
    int maximumZ = 0;
};
inline Cells CellsOf(const NavSource& source) {
    Cells cells{source.voxel.size, std::numeric_limits<int>::max(), std::numeric_limits<int>::min(), std::numeric_limits<int>::max(),
                std::numeric_limits<int>::min()};
    for (const Math::Aabbd& box : source.solids) {
        cells.minimumX = std::min(cells.minimumX, static_cast<int>(std::floor(box.minimum.x / cells.size)));
        cells.maximumX = std::max(cells.maximumX, static_cast<int>(std::ceil(box.maximum.x / cells.size)));
        cells.minimumZ = std::min(cells.minimumZ, static_cast<int>(std::floor(box.minimum.z / cells.size)));
        cells.maximumZ = std::max(cells.maximumZ, static_cast<int>(std::ceil(box.maximum.z / cells.size)));
    }
    return cells;
}

struct Agreement final {
    std::size_t walkable = 0;
    // On the surface, where a body somewhere in the cell is inside a solid or over a drop.
    std::size_t unsafe = 0;
    // Not on the surface, with nothing within the radius and a cell's diagonal that could be why.
    std::size_t unexplained = 0;
};

// Every floor of every cell, the surface's answer against the boxes'.
inline Agreement CompareWithSolids(const BakedSurface& surface) {
    const NavSource& source = surface.source;
    const Cells cells = CellsOf(source);
    const double radius = source.body.radius;
    const double step = source.body.maxStep;
    const auto near = [&](const double x, const double z, const double floor) {
        const auto floors = FloorsAt(source, x, z);
        return std::any_of(floors.begin(), floors.end(), [&](const double other) { return std::abs(other - floor) <= step + 1e-6; });
    };
    Agreement agreement;
    for (int cellZ = cells.minimumZ; cellZ < cells.maximumZ; ++cellZ) {
        for (int cellX = cells.minimumX; cellX < cells.maximumX; ++cellX) {
            const double x = (cellX + 0.5) * cells.size;
            const double z = (cellZ + 0.5) * cells.size;
            for (const double floor : FloorsAt(source, x, z)) {
                // Too low to stand up in.
                if (Touches(source, {x, floor, z}, 0.001)) continue;
                if (OnSurface(surface.mesh, x, floor, z)) {
                    ++agreement.walkable;
                    bool safe = true;
                    for (const double cornerX : {x, cellX * cells.size, (cellX + 1) * cells.size}) {
                        for (const double cornerZ : {z, cellZ * cells.size, (cellZ + 1) * cells.size}) {
                            safe = safe && !Touches(source, {cornerX, floor, cornerZ}, radius);
                        }
                    }
                    for (const Math::Vec3d& way : {Math::Vec3d{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}}) {
                        safe = safe && near(x + way.x * radius, z + way.z * radius, floor);
                    }
                    if (!safe) ++agreement.unsafe;
                } else {
                    const double margin = radius + 1.5 * cells.size;
                    bool explained = Touches(source, {x, floor, z}, margin);
                    const int reach = static_cast<int>(std::ceil(margin / cells.size));
                    for (int dz = -reach; dz <= reach && !explained; ++dz) {
                        for (int dx = -reach; dx <= reach && !explained; ++dx) {
                            if (std::hypot(dx, dz) * cells.size <= margin) explained = !near(x + dx * cells.size, z + dz * cells.size, floor);
                        }
                    }
                    if (!explained) ++agreement.unexplained;
                }
            }
        }
    }
    return agreement;
}

// Points on the surface, the same for the same seed: a cell's middle at its floor's height.
class SurfacePoints final {
public:
    SurfacePoints(const BakedSurface& surface, const std::uint64_t seed) : state_(seed) {
        const Cells cells = CellsOf(surface.source);
        for (int z = cells.minimumZ; z < cells.maximumZ; ++z) {
            for (int x = cells.minimumX; x < cells.maximumX; ++x) {
                const double middleX = (x + 0.5) * cells.size;
                const double middleZ = (z + 0.5) * cells.size;
                for (const double floor : FloorsAt(surface.source, middleX, middleZ)) {
                    if (!OnSurface(surface.mesh, middleX, floor, middleZ) || Touches(surface.source, {middleX, floor, middleZ}, 0.001)) continue;
                    points_.push_back({static_cast<float>(middleX), static_cast<float>(floor), static_cast<float>(middleZ)});
                }
            }
        }
        REQUIRE_FALSE(points_.empty());
    }
    // Only the points at this height.
    void KeepHeight(const float height) {
        std::erase_if(points_, [height](const Math::Vec3& point) { return point.y != height; });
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
    constexpr double kTouching = 1e-5;
    const double size = surface.source.voxel.size;
    const auto middle = [size](const double at) { return (std::floor(at / size) + 0.5) * size; };
    std::vector<double> floors;
    for (const double cellX : {middle(x - kTouching), middle(x + kTouching)}) {
        for (const double cellZ : {middle(z - kTouching), middle(z + kTouching)}) {
            for (const double floor : FloorsAt(surface.source, cellX, cellZ)) {
                if (OnSurface(surface.mesh, cellX, floor, cellZ)) floors.push_back(floor);
            }
        }
    }
    return floors;
}

// Moves the body, a capsule lifted by one step, along a path over the surface's floors, and returns how deep it was in
// a solid at worst (0 for never), or infinity when the surface had no floor to go on to.
inline double DeepestOnPath(const BakedSurface& surface, const Physics::BoxSet& solids, const Nav::Path& path) {
    const NavSource& source = surface.source;
    const float radius = source.body.radius;
    const float low = source.body.maxStep + radius;
    const float high = std::max(low, source.body.height - radius);
    const Physics::Capsule body{{0, low, 0}, {0, high, 0}, radius};
    double deepest = 0.0;
    double feet = path.points.front().y;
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
                if (*contact) deepest = std::max(deepest, -static_cast<double>((*contact)->contact.distance));
            }
            if (!std::isfinite(next)) return std::numeric_limits<double>::infinity();
            feet = next;
        }
    }
    return deepest;
}

inline Physics::BoxSet BoxesOf(const NavSource& source) {
    std::vector<Math::Aabb> boxes;
    for (const Math::Aabbd& box : source.solids) boxes.push_back({Math::ToVec3(box.minimum), Math::ToVec3(box.maximum)});
    auto set = Physics::BoxSet::Build(boxes);
    REQUIRE(set.has_value());
    return std::move(*set);
}

// The length a path is measured against, on a surface of one height: the shortest way from cell to cell (eight
// directions), then straightened wherever one of its points sees a later one. -1 when there is none.
class FlatBaseline final {
public:
    explicit FlatBaseline(const BakedSurface& surface) : cells_(CellsOf(surface.source)), width_(cells_.maximumX - cells_.minimumX) {
        for (int z = cells_.minimumZ; z < cells_.maximumZ; ++z) {
            for (int x = cells_.minimumX; x < cells_.maximumX; ++x) {
                open_.push_back(OnSurface(surface.mesh, (x + 0.5) * cells_.size, 0.0, (z + 0.5) * cells_.size));
            }
        }
    }

    [[nodiscard]] double Length(const Math::Vec3 start, const Math::Vec3 goal) const {
        const int first = CellAt(start.x, start.z);
        const int last = CellAt(goal.x, goal.z);
        std::vector<double> travelled(open_.size(), std::numeric_limits<double>::infinity());
        std::vector<int> from(open_.size(), -1);
        using Entry = std::pair<double, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
        travelled[static_cast<std::size_t>(first)] = 0.0;
        queue.push({0.0, first});
        while (!queue.empty() && queue.top().second != last) {
            const auto [distance, cell] = queue.top();
            queue.pop();
            if (distance > travelled[static_cast<std::size_t>(cell)]) continue;
            for (int dz = -1; dz <= 1; ++dz) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int x = cell % width_ + dx;
                    const int z = cell / width_ + dz;
                    // A diagonal needs both cells beside it.
                    if (!Open(x, z) || !Open(cell % width_, z) || !Open(x, cell / width_)) continue;
                    const double through = distance + std::sqrt(dx * dx + dz * dz) * cells_.size;
                    const auto beside = static_cast<std::size_t>(z * width_ + x);
                    if (through >= travelled[beside]) continue;
                    travelled[beside] = through;
                    from[beside] = cell;
                    queue.push({through, z * width_ + x});
                }
            }
        }
        if (!std::isfinite(travelled[static_cast<std::size_t>(last)])) return -1.0;
        std::vector<int> way;
        for (int cell = last; cell != -1; cell = from[static_cast<std::size_t>(cell)]) way.push_back(cell);
        double length = 0.0;
        for (std::size_t i = 0; i + 1 < way.size();) {
            std::size_t next = way.size() - 1;
            while (next > i + 1 && !Sees(way[i], way[next])) --next;
            length += std::hypot(way[next] % width_ - way[i] % width_, way[next] / width_ - way[i] / width_) * cells_.size;
            i = next;
        }
        return length;
    }

private:
    [[nodiscard]] int CellAt(const float x, const float z) const {
        return (static_cast<int>(std::floor(z / cells_.size)) - cells_.minimumZ) * width_ + static_cast<int>(std::floor(x / cells_.size)) -
               cells_.minimumX;
    }
    [[nodiscard]] bool Open(const int x, const int z) const {
        return x >= 0 && x < width_ && z >= 0 && z * width_ < static_cast<int>(open_.size()) && open_[static_cast<std::size_t>(z * width_ + x)];
    }
    [[nodiscard]] bool Sees(const int a, const int b) const {
        const int dx = b % width_ - a % width_;
        const int dz = b / width_ - a / width_;
        const int samples = 8 * std::max(std::abs(dx), std::abs(dz));
        for (int i = 0; i <= samples; ++i) {
            const double t = static_cast<double>(i) / samples;
            if (!Open(static_cast<int>(std::floor(a % width_ + 0.5 + dx * t)), static_cast<int>(std::floor(a / width_ + 0.5 + dz * t)))) return false;
        }
        return true;
    }

    Cells cells_;
    int width_;
    std::vector<bool> open_;
};

} // namespace voxel_map_editor::test
