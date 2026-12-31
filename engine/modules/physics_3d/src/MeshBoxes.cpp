#include "engine/physics_3d/MeshBoxes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Physics3d {

namespace {

// Lengths are whole units from here on. No product below leaves 64 bits as long as a mesh is at most kMostAcross long: a
// normal is two products of edges (2^41), and its product with a position is three of 2^61.
constexpr double kUnitsPerMetre = 4096.0;
constexpr double kMostFromOrigin = 2048.0;
constexpr float kMostAcross = 256.0F;
// How many different flat heights are cut at along an axis, and how many cells the rest is cut into at the least.
constexpr std::int64_t kMostAlong = 128;

using Units = std::array<std::int64_t, 3>;
using Cell = std::array<std::uint32_t, 3>;

struct Triangle final {
    std::array<Units, 3> corners{};
};

Units operator-(const Units& a, const Units& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Units Cross(const Units& a, const Units& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
std::int64_t Dot(const Units& a, const Units& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

std::int64_t ToUnits(const float metres) {
    return static_cast<std::int64_t>(std::floor(static_cast<double>(metres) * kUnitsPerMetre + 0.5));
}
float ToMetres(const std::int64_t units) { return static_cast<float>(static_cast<double>(units) / kUnitsPerMetre); }
std::int64_t DividedUp(const std::int64_t a, const std::int64_t b) { return (a + b - 1) / b; }

std::int64_t Lowest(const Triangle& triangle, const std::size_t axis) {
    return std::min({triangle.corners[0][axis], triangle.corners[1][axis], triangle.corners[2][axis]});
}
std::int64_t Highest(const Triangle& triangle, const std::size_t axis) {
    return std::max({triangle.corners[0][axis], triangle.corners[1][axis], triangle.corners[2][axis]});
}

Physics3dError Invalid(const char* message, std::string detail = {}) {
    return Physics3dError{Physics3dErrorCode::InvalidMesh, message, std::move(detail)};
}

Base::Result<std::vector<Triangle>, Physics3dError> TrianglesOf(const std::span<const Math::Vec3> vertices,
                                                                const std::span<const std::uint32_t> indices) {
    if (indices.size() % 3 != 0) return Base::Err(Invalid("the indices are not three for each triangle"));
    std::vector<Units> positions;
    positions.reserve(vertices.size());
    for (const Math::Vec3 at : vertices) {
        const auto isNear = [](const float v) { return std::abs(static_cast<double>(v)) <= kMostFromOrigin; }; // false for a NaN
        if (!isNear(at.x) || !isNear(at.y) || !isNear(at.z)) {
            return Base::Err(Invalid("a vertex is not finite or is over 2048 m from the origin",
                                     "vertex " + std::to_string(positions.size())));
        }
        positions.push_back({ToUnits(at.x), ToUnits(at.y), ToUnits(at.z)});
    }
    std::vector<Triangle> triangles;
    triangles.reserve(indices.size() / 3);
    for (std::size_t i = 0; i < indices.size(); i += 3) {
        Triangle triangle;
        for (std::size_t corner = 0; corner < 3; ++corner) {
            if (indices[i + corner] >= positions.size()) {
                return Base::Err(Invalid("an index names no vertex", "index " + std::to_string(i + corner)));
            }
            triangle.corners[corner] = positions[indices[i + corner]];
        }
        triangles.push_back(triangle);
    }
    return triangles;
}

// The space round some triangles.
struct Extent final {
    Units low;
    Units high;
};

// The space round each part: the triangles that hang together by their corners.
std::vector<Extent> PartsOf(const std::span<const Triangle> triangles) {
    std::vector<Units> corners;
    corners.reserve(triangles.size() * 3);
    for (const Triangle& triangle : triangles) corners.insert(corners.end(), triangle.corners.begin(), triangle.corners.end());
    std::sort(corners.begin(), corners.end());
    corners.erase(std::unique(corners.begin(), corners.end()), corners.end());
    const auto indexOf = [&](const Units& corner) {
        return static_cast<std::size_t>(std::lower_bound(corners.begin(), corners.end(), corner) - corners.begin());
    };
    // Each corner names another of its part, and the one that names itself stands for the part.
    std::vector<std::size_t> names(corners.size());
    std::iota(names.begin(), names.end(), std::size_t{0});
    const auto partOf = [&](std::size_t corner) {
        while (names[corner] != corner) corner = names[corner] = names[names[corner]];
        return corner;
    };
    for (const Triangle& triangle : triangles) {
        const std::size_t first = partOf(indexOf(triangle.corners[0]));
        names[partOf(indexOf(triangle.corners[1]))] = first;
        names[partOf(indexOf(triangle.corners[2]))] = partOf(first);
    }
    constexpr std::int64_t kFar = std::numeric_limits<std::int64_t>::max();
    std::vector<Extent> extents(corners.size(), Extent{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}});
    for (std::size_t i = 0; i < corners.size(); ++i) {
        Extent& extent = extents[partOf(i)];
        for (std::size_t axis = 0; axis < 3; ++axis) {
            extent.low[axis] = std::min(extent.low[axis], corners[i][axis]);
            extent.high[axis] = std::max(extent.high[axis], corners[i][axis]);
        }
    }
    std::erase_if(extents, [](const Extent& extent) { return extent.low[0] > extent.high[0]; });
    return extents;
}

// Where space is cut along each axis; cell i is between cuts i and i + 1.
using Cuts = std::array<std::vector<std::int64_t>, 3>;

// At the flat surfaces, so that they are faces of cells; at the ends of each part, so that round bars side by side keep the
// gaps between them; and between those so that no cell is over `cell` long.
std::vector<std::int64_t> CutsAlong(const std::size_t axis, const std::span<const Triangle> triangles,
                                    const std::span<const Extent> parts, const std::int64_t low, const std::int64_t high,
                                    const std::int64_t cell, const std::int64_t shell) {
    // All of it is flat: the surfaces go through the middle of one cell, which makes that cell solid.
    if (low == high) return {low - DividedUp(shell, 2), high + DividedUp(shell, 2)};
    std::vector<std::int64_t> flats{low, high};
    for (const Triangle& triangle : triangles) {
        if (Lowest(triangle, axis) == Highest(triangle, axis)) flats.push_back(Lowest(triangle, axis));
    }
    for (const Extent& part : parts) flats.insert(flats.end(), {part.low[axis], part.high[axis]});
    std::sort(flats.begin(), flats.end());
    flats.erase(std::unique(flats.begin(), flats.end()), flats.end());
    if (static_cast<std::int64_t>(flats.size()) > kMostAlong) {
        const std::int64_t apart = DividedUp(high - low, kMostAlong);
        std::vector<std::int64_t> kept{low};
        for (const std::int64_t flat : flats) {
            if (flat - kept.back() >= apart && high - flat >= apart) kept.push_back(flat);
        }
        kept.push_back(high);
        flats = std::move(kept);
    }
    const std::int64_t most = std::max(cell, DividedUp(high - low, kMostAlong));
    std::vector<std::int64_t> cuts{low};
    for (std::size_t i = 1; i < flats.size(); ++i) {
        const std::int64_t from = flats[i - 1];
        const std::int64_t parts = DividedUp(flats[i] - from, most);
        for (std::int64_t part = 1; part <= parts; ++part) cuts.push_back(from + (flats[i] - from) * part / parts);
    }
    return cuts;
}

// What is known of the cells between the cuts. A wall is a surface that lies on the lower face of a cell along an axis;
// one more cell is kept at the end of each axis for the walls on the last cut.
class Grid final {
public:
    static constexpr std::uint8_t kSolid = 1;
    static constexpr std::uint8_t kOutside = 2;
    static constexpr std::array<std::uint8_t, 3> kWall{4, 8, 16};

    explicit Grid(Cuts cuts) : cuts_(std::move(cuts)) {
        for (std::size_t axis = 0; axis < 3; ++axis) size_[axis] = static_cast<std::uint32_t>(cuts_[axis].size() - 1);
        marks_.resize(std::size_t{size_[0] + 1} * (size_[1] + 1) * (size_[2] + 1));
    }

    [[nodiscard]] const Cuts& Along() const noexcept { return cuts_; }
    [[nodiscard]] const Cell& Size() const noexcept { return size_; }
    [[nodiscard]] bool Is(const Cell& cell, const std::uint8_t mark) const { return (marks_[At(cell)] & mark) != 0; }
    void Mark(const Cell& cell, const std::uint8_t mark) { marks_[At(cell)] |= mark; }

    template <class Visit>
    void ForEachCell(Visit&& visit) const {
        Cell cell{};
        for (cell[2] = 0; cell[2] < size_[2]; ++cell[2]) {
            for (cell[1] = 0; cell[1] < size_[1]; ++cell[1]) {
                for (cell[0] = 0; cell[0] < size_[0]; ++cell[0]) visit(std::as_const(cell));
            }
        }
    }

private:
    [[nodiscard]] std::size_t At(const Cell& cell) const {
        return (std::size_t{cell[2]} * (size_[1] + 1) + cell[1]) * (size_[0] + 1) + cell[0];
    }

    Cuts cuts_;
    Cell size_{};
    std::vector<std::uint8_t> marks_;
};

// Marks what one triangle does to the cells: a wall where it lies on their faces, solid where it goes through their inside.
// A cell it only touches is neither, which is what lets a cell end exactly at a surface. The separating axes of a triangle
// and a box, with "touching" as separate (Akenine-Möller, "Fast 3D Triangle-Box Overlap Testing", 2001).
void MarkTriangle(Grid& grid, const Triangle& triangle) {
    const std::array<Units, 3> edges{triangle.corners[1] - triangle.corners[0], triangle.corners[2] - triangle.corners[1],
                                     triangle.corners[0] - triangle.corners[2]};
    const Units normal = Cross(edges[0], edges[1]);
    if (normal == Units{}) return;

    // The axis whose faces it lies on, or 3.
    std::size_t wall = 3;
    Cell first{};
    Cell last{}; // past the last
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const std::vector<std::int64_t>& cuts = grid.Along()[axis];
        const std::int64_t low = Lowest(triangle, axis);
        const std::int64_t high = Highest(triangle, axis);
        const auto at = std::lower_bound(cuts.begin(), cuts.end(), low);
        if (low == high && at != cuts.end() && *at == low) {
            wall = axis;
            first[axis] = static_cast<std::uint32_t>(at - cuts.begin());
            last[axis] = first[axis] + 1;
            continue;
        }
        // The cells that end after its lowest point and start before its highest.
        first[axis] = static_cast<std::uint32_t>(std::upper_bound(cuts.begin(), cuts.end(), low) - cuts.begin() - 1);
        last[axis] = static_cast<std::uint32_t>(std::lower_bound(cuts.begin(), cuts.end(), high) - cuts.begin());
        last[axis] = std::max(last[axis], first[axis] + 1);
    }

    struct Axis final {
        Units along;
        std::int64_t low;
        std::int64_t high;
    };
    std::vector<Axis> axes;
    const auto add = [&](const Units& along) {
        if (along == Units{}) return;
        const std::array<std::int64_t, 3> at{Dot(along, triangle.corners[0]), Dot(along, triangle.corners[1]),
                                             Dot(along, triangle.corners[2])};
        axes.push_back({along, *std::min_element(at.begin(), at.end()), *std::max_element(at.begin(), at.end())});
    };
    if (wall == 3) add(normal);
    for (std::size_t axis = 0; axis < 3; ++axis) {
        // On a face everything is in that plane, and only the directions in it part anything.
        if (wall != 3 && axis != wall) continue;
        Units unit{};
        unit[axis] = 1;
        for (const Units& edge : edges) add(Cross(edge, unit));
    }

    const Cuts& cuts = grid.Along();
    const auto isApart = [&](const Cell& cell) {
        return std::ranges::any_of(axes, [&](const Axis& axis) {
            std::int64_t low = 0;
            std::int64_t high = 0;
            for (std::size_t i = 0; i < 3; ++i) {
                const std::int64_t from = axis.along[i] * cuts[i][cell[i]];
                const std::int64_t to = i == wall ? from : axis.along[i] * cuts[i][cell[i] + 1];
                low += std::min(from, to);
                high += std::max(from, to);
            }
            return high <= axis.low || low >= axis.high;
        });
    };
    const std::uint8_t mark = wall == 3 ? Grid::kSolid : Grid::kWall[wall];
    Cell cell{};
    for (cell[2] = first[2]; cell[2] < last[2]; ++cell[2]) {
        for (cell[1] = first[1]; cell[1] < last[1]; ++cell[1]) {
            for (cell[0] = first[0]; cell[0] < last[0]; ++cell[0]) {
                if (!isApart(cell)) grid.Mark(cell, mark);
            }
        }
    }
}

// From all round the mesh through every cell that is not solid, but not through a wall.
void MarkOutside(Grid& grid) {
    std::vector<Cell> reached;
    const auto reach = [&](const Cell& cell) {
        if (grid.Is(cell, Grid::kSolid | Grid::kOutside)) return;
        grid.Mark(cell, Grid::kOutside);
        reached.push_back(cell);
    };
    const auto above = [](Cell cell, const std::size_t axis) {
        ++cell[axis];
        return cell;
    };
    grid.ForEachCell([&](const Cell& cell) {
        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (cell[axis] == 0 && !grid.Is(cell, Grid::kWall[axis])) reach(cell);
            if (cell[axis] + 1 == grid.Size()[axis] && !grid.Is(above(cell, axis), Grid::kWall[axis])) reach(cell);
        }
    });
    while (!reached.empty()) {
        const Cell cell = reached.back();
        reached.pop_back();
        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (cell[axis] > 0 && !grid.Is(cell, Grid::kWall[axis])) {
                Cell below = cell;
                --below[axis];
                reach(below);
            }
            const Cell next = above(cell, axis);
            if (next[axis] < grid.Size()[axis] && !grid.Is(next, Grid::kWall[axis])) reach(next);
        }
    }
}

// Which cells are inside the boxes, and the cuts between them.
struct Solids final {
    Cuts cuts;
    Cell size{};
    std::vector<std::uint8_t> inside;

    explicit Solids(Cuts between) : cuts(std::move(between)) {
        for (std::size_t axis = 0; axis < 3; ++axis) size[axis] = static_cast<std::uint32_t>(cuts[axis].size() - 1);
        inside.resize(std::size_t{size[0]} * size[1] * size[2]);
    }
    [[nodiscard]] std::uint8_t& At(const Cell& cell) {
        return inside[(std::size_t{cell[2]} * size[1] + cell[1]) * size[0] + cell[0]];
    }
};

// What a line from a wall meets on one side of it: how many surfaces, and where the first one is (the end of the mesh when
// there is none).
struct Beyond final {
    int surfaces = 0;
    std::int64_t first = 0;
};
Beyond LookFrom(const Grid& grid, const Cell& wall, const std::size_t axis, const bool isUpwards) {
    const std::vector<std::int64_t>& along = grid.Along()[axis];
    const std::uint32_t end = grid.Size()[axis];
    Beyond beyond{0, isUpwards ? along.back() : along.front()};
    const auto meet = [&](const std::uint32_t cut) {
        if (beyond.surfaces++ == 0) beyond.first = along[cut];
    };
    bool isThrough = false; // cells side by side that surfaces go through are one surface
    Cell cell = wall;
    for (std::uint32_t at = wall[axis]; at != (isUpwards ? end : 0U);) {
        cell[axis] = isUpwards ? at : at - 1;
        const bool isSolid = grid.Is(cell, Grid::kSolid);
        if (isSolid && !isThrough) meet(at);
        isThrough = isSolid;
        at = isUpwards ? at + 1 : at - 1;
        cell[axis] = at;
        if (grid.Is(cell, Grid::kWall[axis])) meet(at);
    }
    return beyond;
}

// The solid cells, those the outside did not reach, and a shell at each wall with nothing on either side. The shells get
// cuts of their own instead of boxes laid over the others, so that no two boxes overlap (BoxSetFlags::FixInternalEdges
// takes only boxes that meet).
Solids SolidsOf(const Grid& grid, const std::int64_t shell) {
    struct Shell final {
        std::size_t axis;
        Cell wall;
        std::int64_t from;
        std::int64_t to;
    };
    const Cell& size = grid.Size();
    const auto isEmpty = [&](const Cell& cell) { return grid.Is(cell, Grid::kOutside); };
    std::vector<Shell> shells;
    Cuts cuts = grid.Along();
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const std::vector<std::int64_t>& along = grid.Along()[axis];
        const auto add = [&](const Cell& wall) {
            if (!grid.Is(wall, Grid::kWall[axis])) return;
            if (wall[axis] < size[axis] && !isEmpty(wall)) return;
            if (wall[axis] > 0) {
                Cell below = wall;
                --below[axis];
                if (!isEmpty(below)) return;
            }
            const std::int64_t at = along[wall[axis]];
            // Its back is the side with an odd number of surfaces beyond it: a leg without its bottom is thickened inwards.
            // Where that does not tell, as for a single sheet, it is the side the middle of the mesh is on.
            const Beyond above = LookFrom(grid, wall, axis, true);
            const Beyond under = LookFrom(grid, wall, axis, false);
            const bool isTold = above.surfaces % 2 != under.surfaces % 2;
            const bool isUpwards = isTold ? above.surfaces % 2 != 0 : at - along.front() < along.back() - at;
            const std::int64_t from = isUpwards ? at : std::max(at - shell, under.first);
            const std::int64_t to = isUpwards ? std::min(at + shell, above.first) : at;
            shells.push_back({axis, wall, from, to});
            cuts[axis].push_back(isUpwards ? to : from);
        };
        grid.ForEachCell([&](const Cell& cell) {
            add(cell);
            if (cell[axis] + 1 != size[axis]) return;
            Cell end = cell;
            ++end[axis];
            add(end);
        });
    }
    for (std::vector<std::int64_t>& along : cuts) {
        std::sort(along.begin(), along.end());
        along.erase(std::unique(along.begin(), along.end()), along.end());
    }

    Solids solids(std::move(cuts));
    const auto fill = [&](const Units& from, const Units& to) {
        Cell first{};
        Cell last{};
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const std::vector<std::int64_t>& along = solids.cuts[axis];
            first[axis] = static_cast<std::uint32_t>(std::lower_bound(along.begin(), along.end(), from[axis]) - along.begin());
            last[axis] = static_cast<std::uint32_t>(std::lower_bound(along.begin(), along.end(), to[axis]) - along.begin());
        }
        Cell cell{};
        for (cell[2] = first[2]; cell[2] < last[2]; ++cell[2]) {
            for (cell[1] = first[1]; cell[1] < last[1]; ++cell[1]) {
                for (cell[0] = first[0]; cell[0] < last[0]; ++cell[0]) solids.At(cell) = 1;
            }
        }
    };
    const auto corner = [&](const Cell& cell, const std::uint32_t further) {
        Units at{};
        for (std::size_t axis = 0; axis < 3; ++axis) {
            at[axis] = grid.Along()[axis][std::min<std::size_t>(cell[axis] + further, grid.Along()[axis].size() - 1)];
        }
        return at;
    };
    grid.ForEachCell([&](const Cell& cell) {
        if (!isEmpty(cell)) fill(corner(cell, 0), corner(cell, 1));
    });
    for (const Shell& one : shells) {
        Units from = corner(one.wall, 0);
        Units to = corner(one.wall, 1);
        from[one.axis] = one.from;
        to[one.axis] = one.to;
        fill(from, to);
    }
    return solids;
}

struct CellBox final {
    Cell from{};
    Cell to{}; // past the last
};

// Lengthens along axis the boxes in open that found goes on with, and adds the rest of found to boxes. Both are in the
// order isBefore gives; open is then the boxes that end where found does.
template <class Before>
void GoOn(std::vector<CellBox>& boxes, std::vector<std::size_t>& open, const std::span<const CellBox> found, const std::size_t axis,
          const Before isBefore) {
    std::vector<std::size_t> next;
    auto at = open.begin();
    for (const CellBox& one : found) {
        while (at != open.end() && isBefore(boxes[*at], one)) ++at;
        const auto isSame = [&](const CellBox& box) {
            for (std::size_t other = 0; other < 3; ++other) {
                if (other != axis && (box.from[other] != one.from[other] || box.to[other] != one.to[other])) return false;
            }
            return true;
        };
        if (at != open.end() && isSame(boxes[*at])) {
            boxes[*at].to[axis] = one.to[axis];
            next.push_back(*at);
        } else {
            next.push_back(boxes.size());
            boxes.push_back(one);
        }
    }
    open = std::move(next);
}

// Runs of solid cells along a; equal runs side by side along b are a rectangle, and equal rectangles along c are a box.
std::vector<CellBox> BoxesAlong(Solids& solids, const std::size_t a, const std::size_t b, const std::size_t c) {
    std::vector<CellBox> boxes;
    std::vector<std::size_t> openBoxes;
    Cell cell{};
    for (cell[c] = 0; cell[c] < solids.size[c]; ++cell[c]) {
        std::vector<CellBox> flat;
        std::vector<std::size_t> openFlat;
        for (cell[b] = 0; cell[b] < solids.size[b]; ++cell[b]) {
            std::vector<CellBox> runs;
            bool isGoing = false;
            for (cell[a] = 0; cell[a] < solids.size[a]; ++cell[a]) {
                const bool isSolid = solids.At(cell) != 0;
                if (isSolid && !isGoing) runs.push_back({cell, {}});
                if (isSolid) runs.back().to = {cell[0] + 1, cell[1] + 1, cell[2] + 1};
                isGoing = isSolid;
            }
            GoOn(flat, openFlat, runs, b, [a](const CellBox& x, const CellBox& y) { return x.from[a] < y.from[a]; });
        }
        GoOn(boxes, openBoxes, flat, c, [a, b](const CellBox& x, const CellBox& y) {
            return x.from[b] < y.from[b] || (x.from[b] == y.from[b] && x.from[a] < y.from[a]);
        });
    }
    return boxes;
}

} // namespace

Base::Result<std::vector<Math::Aabb>, Physics3dError> BoxesOfMesh(const std::span<const Math::Vec3> vertices,
                                                                  const std::span<const std::uint32_t> triangles,
                                                                  const MeshBoxesConfig& config) {
    GYO_ASSERT(std::isfinite(config.cell) && config.cell * kUnitsPerMetre >= 1.0);
    GYO_ASSERT(std::isfinite(config.shell) && config.shell * kUnitsPerMetre >= 1.0);
    const std::int64_t cell = ToUnits(std::min(config.cell, kMostAcross));
    const std::int64_t shell = ToUnits(std::min(config.shell, kMostAcross));
    auto read = TrianglesOf(vertices, triangles);
    if (!read) return Base::Err(std::move(read).error());
    std::vector<Triangle>& mesh = *read;
    std::erase_if(mesh, [](const Triangle& one) {
        return Cross(one.corners[1] - one.corners[0], one.corners[2] - one.corners[0]) == Units{};
    });
    if (mesh.empty()) return std::vector<Math::Aabb>{};

    Units origin{};
    Units far{};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        std::int64_t low = Lowest(mesh.front(), axis);
        std::int64_t high = low;
        for (const Triangle& one : mesh) {
            low = std::min(low, Lowest(one, axis));
            high = std::max(high, Highest(one, axis));
        }
        if (high - low > ToUnits(kMostAcross)) return Base::Err(Invalid("the mesh is over 256 m along an axis"));
        // Counted from its lowest corner, so that the products stay small wherever the mesh is.
        origin[axis] = low;
        for (Triangle& one : mesh) {
            for (Units& corner : one.corners) corner[axis] -= low;
        }
        far[axis] = high - low;
    }
    const std::vector<Extent> parts = PartsOf(mesh);
    Cuts cuts;
    for (std::size_t axis = 0; axis < 3; ++axis) cuts[axis] = CutsAlong(axis, mesh, parts, 0, far[axis], cell, shell);

    Grid grid(std::move(cuts));
    for (const Triangle& one : mesh) MarkTriangle(grid, one);
    MarkOutside(grid);
    Solids solids = SolidsOf(grid, shell);

    // Which way the runs go decides how many boxes there are; the first of the fewest is taken.
    constexpr std::array<Cell, 6> kOrders{{{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}}};
    std::vector<CellBox> fewest;
    for (const Cell& order : kOrders) {
        auto boxes = BoxesAlong(solids, order[0], order[1], order[2]);
        if (fewest.empty() || boxes.size() < fewest.size()) fewest = std::move(boxes);
    }
    std::vector<Math::Aabb> out;
    out.reserve(fewest.size());
    for (const CellBox& box : fewest) {
        const auto at = [&](const Cell& cell) {
            const auto along = [&](const std::size_t axis) { return ToMetres(origin[axis] + solids.cuts[axis][cell[axis]]); };
            return Math::Vec3{along(0), along(1), along(2)};
        };
        out.push_back({at(box.from), at(box.to)});
    }
    return out;
}

} // namespace GYO::Engine::Physics3d
