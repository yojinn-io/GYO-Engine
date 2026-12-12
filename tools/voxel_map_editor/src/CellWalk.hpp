#pragma once

#include "voxel_map_editor/Grid.hpp"

#include "engine/math/geometry/Ray.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <optional>

// The cells a world ray passes through, in order (Amanatides and Woo's grid walk), in cell coordinates relative to a
// grid's origin. Shared by picking and the laser.
namespace voxel_map_editor {

class CellWalk final {
public:
    // nullopt when the ray is not finite or starts far beyond any cell (+-2^30), so walking cannot overflow.
    [[nodiscard]] static std::optional<CellWalk> Start(const GridDocument& document,
                                                       const GYO::Engine::Math::Ray& ray) noexcept {
        CellWalk walk;
        const double size = document.cellSize;
        walk.origin_ = {ray.origin.x / size - document.origin[0], ray.origin.y / size - document.origin[1],
                        ray.origin.z / size - document.origin[2]};
        walk.direction_ = {ray.direction.x, ray.direction.y, ray.direction.z};
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const double start = std::floor(walk.origin_[axis]);
            if (!std::isfinite(walk.direction_[axis]) || !std::isfinite(start) || start < -kFar || start > kFar)
                return std::nullopt;
            walk.cell_[axis] = static_cast<std::int32_t>(start);
            if (walk.direction_[axis] > 0.0) {
                walk.step_[axis] = 1;
                walk.delta_[axis] = 1.0 / walk.direction_[axis];
                walk.next_[axis] = (start + 1.0 - walk.origin_[axis]) * walk.delta_[axis];
            } else if (walk.direction_[axis] < 0.0) {
                walk.step_[axis] = -1;
                walk.delta_[axis] = -1.0 / walk.direction_[axis];
                walk.next_[axis] = (walk.origin_[axis] - start) * walk.delta_[axis];
            } else {
                walk.delta_[axis] = kInfinity;
                walk.next_[axis] = kInfinity;
            }
        }
        return walk;
    }

    [[nodiscard]] const Vec3i& Cell() const noexcept { return cell_; }
    // The face the walk entered the current cell through; zero for the first cell.
    [[nodiscard]] const Vec3i& Normal() const noexcept { return normal_; }
    // The ray parameter (in cells) where the walk entered the current cell.
    [[nodiscard]] double Entered() const noexcept { return entered_; }
    // The ray in relative cell coordinates.
    [[nodiscard]] const std::array<double, 3>& Origin() const noexcept { return origin_; }
    [[nodiscard]] const std::array<double, 3>& Direction() const noexcept { return direction_; }

    // Steps into the next cell; false when the ray has no direction.
    bool Advance() noexcept {
        std::size_t axis = 0;
        if (next_[1] < next_[axis]) axis = 1;
        if (next_[2] < next_[axis]) axis = 2;
        if (next_[axis] == kInfinity) return false;
        entered_ = next_[axis];
        cell_[axis] += step_[axis];
        next_[axis] += delta_[axis];
        normal_ = {0, 0, 0};
        normal_[axis] = -step_[axis];
        return true;
    }

private:
    static constexpr double kInfinity = std::numeric_limits<double>::infinity();
    static constexpr double kFar = static_cast<double>(1 << 30);

    std::array<double, 3> origin_{};
    std::array<double, 3> direction_{};
    Vec3i cell_{};
    Vec3i normal_{};
    std::array<int, 3> step_{};
    std::array<double, 3> next_{};  // ray parameter at the next boundary on each axis
    std::array<double, 3> delta_{}; // ray parameter across one cell on each axis
    double entered_{};
};

} // namespace voxel_map_editor
