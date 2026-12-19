#include "voxel_map_editor/Tools.hpp"

#include "CellWalk.hpp"

#include "engine/base/Error.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <set>

namespace voxel_map_editor {
namespace {

namespace Base = GYO::Engine::Base;

std::vector<Vec3i> Sorted(const std::set<Vec3i>& cells) { return {cells.begin(), cells.end()}; }

void AddStamp(std::set<Vec3i>& out, const Vec3i& centre, int size, const BrushShape shape) {
    size = std::clamp(size, 1, kMaxBrushSize);
    // lo..hi on every axis; twice the stamp's centre is 2 * lo + size (in cell units).
    const Vec3i lo{centre[0] - (size - 1) / 2, centre[1] - (size - 1) / 2, centre[2] - (size - 1) / 2};
    const std::int64_t r2 = std::int64_t{size} * size; // (2 * radius)^2
    for (std::int32_t y = 0; y < size; ++y)
        for (std::int32_t z = 0; z < size; ++z)
            for (std::int32_t x = 0; x < size; ++x) {
                // Twice the offset of the cell's centre from the stamp's centre.
                const std::int64_t dx = 2 * x + 1 - size;
                const std::int64_t dy = 2 * y + 1 - size;
                const std::int64_t dz = 2 * z + 1 - size;
                if (shape == BrushShape::Sphere && dx * dx + dy * dy + dz * dz > r2) continue;
                if (shape == BrushShape::Cylinder && dx * dx + dz * dz > r2) continue;
                out.insert({lo[0] + x, lo[1] + y, lo[2] + z});
            }
}

} // namespace

std::vector<Vec3i> BrushCells(const Vec3i& centre, const int size, const BrushShape shape) {
    std::set<Vec3i> out;
    AddStamp(out, centre, size, shape);
    return Sorted(out);
}

std::vector<Vec3i> LineCells(const Vec3i& a, const Vec3i& b) {
    std::vector<Vec3i> out;
    std::array<std::int64_t, 3> d{};
    std::array<int, 3> s{};
    std::size_t major = 0;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const std::int64_t delta = std::int64_t{b[axis]} - a[axis];
        d[axis] = std::llabs(delta);
        s[axis] = delta > 0 ? 1 : (delta < 0 ? -1 : 0);
        if (d[axis] > d[major]) major = axis;
    }
    Vec3i p = a;
    out.push_back(p);
    std::array<std::int64_t, 3> error{};
    for (std::size_t axis = 0; axis < 3; ++axis) error[axis] = 2 * d[axis] - d[major];
    for (std::int64_t i = 0; i < d[major]; ++i) {
        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (axis == major) continue;
            if (error[axis] > 0) {
                p[axis] += s[axis];
                error[axis] -= 2 * d[major];
            }
            error[axis] += 2 * d[axis];
        }
        p[major] += s[major];
        out.push_back(p);
    }
    return out;
}

std::vector<Vec3i> StrokeCells(const Vec3i& from, const Vec3i& to, const int size, const BrushShape shape) {
    std::set<Vec3i> out;
    for (const auto& centre : LineCells(from, to)) AddStamp(out, centre, size, shape);
    return Sorted(out);
}

std::vector<Vec3i> ShapeCells(const Vec3i& corner, const Vec3i& other, const BrushShape shape) {
    Vec3i lo{};
    Vec3i hi{};
    std::int64_t count = 1;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        lo[axis] = std::min(corner[axis], other[axis]);
        hi[axis] = std::max(corner[axis], other[axis]);
        const std::int64_t side = std::int64_t{hi[axis]} - lo[axis] + 1;
        // Checked side by side, so the product cannot overflow.
        if (side > kMaxBoxCells || count * side > kMaxBoxCells) return {};
        count *= side;
    }
    // Inside the inscribed shape: the cell's centre, scaled to the box, within the unit circle or sphere. In integers:
    // (2 * (v - lo) + 1 - n)^2 / n^2 summed is at most 1.
    struct Term final {
        std::int64_t numerator{};
        std::int64_t denominator{};
    };
    const auto term = [&](const std::size_t axis, const std::int32_t v) {
        const std::int64_t n = std::int64_t{hi[axis]} - lo[axis] + 1;
        const std::int64_t d = 2 * (std::int64_t{v} - lo[axis]) + 1 - n;
        return Term{d * d, n * n};
    };
    std::vector<Vec3i> out;
    for (std::int32_t y = lo[1]; y <= hi[1]; ++y)
        for (std::int32_t z = lo[2]; z <= hi[2]; ++z)
            for (std::int32_t x = lo[0]; x <= hi[0]; ++x) {
                if (shape != BrushShape::Cube) {
                    const Term tx = term(0, x);
                    const Term ty = term(1, y);
                    const Term tz = term(2, z);
                    // The box has at most 2^20 cells, so the product of the squared sides, and each term below it,
                    // stays within 2^40.
                    const bool inside =
                        shape == BrushShape::Sphere
                            ? tx.numerator * ty.denominator * tz.denominator + ty.numerator * tx.denominator * tz.denominator +
                                      tz.numerator * tx.denominator * ty.denominator <=
                                  tx.denominator * ty.denominator * tz.denominator
                            : tx.numerator * tz.denominator + tz.numerator * tx.denominator <= tx.denominator * tz.denominator;
                    if (!inside) continue;
                }
                out.push_back({x, y, z});
            }
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<Vec3i> LaserCells(const GridDocument& document, const GYO::Engine::Math::Ray& ray, const int size,
                              const std::int32_t maxCells) {
    auto walk = CellWalk::Start(document, ray);
    if (!walk) return {};
    std::set<Vec3i> out;
    for (std::int32_t walked = 0; walked <= maxCells; ++walked) {
        if (CellInRange(document, walk->Cell())) AddStamp(out, walk->Cell(), size, BrushShape::Cube);
        // The same bound as a box: at most kMaxBoxCells cells.
        if (out.size() > static_cast<std::size_t>(kMaxBoxCells)) break;
        if (!walk->Advance()) break;
    }
    return Sorted(out);
}

Result<void> ApplyCells(EditSession& session, const std::span<const Vec3i> cells, const EditMode mode, const Cell value) {
    if (!CellValueFits(session.Document(), value) || (mode != EditMode::Sub && value.block == 0))
        return Base::Err(Error::Make(ErrorCode::InvalidGrid, "the cell value is not one the grid can hold"));
    const bool own = !session.InStroke();
    if (own) session.BeginStroke();
    for (const auto& cell : cells) {
        if (!CellInRange(session.Document(), cell)) continue;
        switch (mode) {
        case EditMode::Add: (void)session.SetCell(cell, value); break;
        case EditMode::Sub: (void)session.SetCell(cell, Cell{}); break;
        case EditMode::Paint: (void)session.PaintCell(cell, value.block); break;
        }
    }
    if (own) session.EndStroke();
    return {};
}

std::optional<EditPlane> PlaneThrough(const PickHit& hit) noexcept {
    if (hit.onPlane) return std::nullopt;
    for (std::size_t axis = 0; axis < 3; ++axis)
        if (hit.normal[axis] != 0) return EditPlane{static_cast<int>(axis), hit.cell[axis] + hit.normal[axis]};
    return std::nullopt;
}

} // namespace voxel_map_editor
