#pragma once

// The grid a posed model and hit shapes are seen on along parallel rays (pvp-hitbox-fit declaration, section 9), one ray
// for each square: which squares a triangle or a shape covers. The coverage counts them (HitboxCoverage.hpp) and the fit
// weighs them (HitboxFit.hpp), so both see a shape alike. A shape is asked with the game's own judgement
// (world::CastAt), so neither can differ from what a shot does.

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/BodyHits.hpp"

#include "engine/math/geometry/Ray.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <span>
#include <utility>

namespace object_fps_pvp::test {

// The direction of the parallel rays, in degrees: the yaw about the up axis (0 along +Z), and how far they go down.
struct ViewAngles final {
    float yaw = 0.0F;
    float down = 0.0F;
};

class ViewGrid final {
public:
    // Over the points and the shapes, and around metres more on every side. square: the side of a square, in metres.
    ViewGrid(ViewAngles view, float square, std::span<const GYO::Engine::Math::Vec3> points, std::span<const character::HitShape> shapes, float around);

    [[nodiscard]] std::size_t Size() const noexcept { return across_ * upward_; }

    // Calls each with the index of every square whose middle the triangle covers, between its outermost edges on each row,
    // and how deep the triangle is there.
    template <class Each>
    void Triangle(const std::array<GYO::Engine::Math::Vec3, 3>& corners, const Each& each) const {
        const std::array<GYO::Engine::Math::Vec3, 3> seen{Project(corners[0]), Project(corners[1]), Project(corners[2])};
        const auto [low, high] = std::minmax({seen[0].y, seen[1].y, seen[2].y});
        const auto [firstRow, endRow] = Rows(low, high);
        for (std::size_t row = firstRow; row < endRow; ++row) {
            const float y = Y(row);
            float from = std::numeric_limits<float>::max();
            float to = -from;
            float fromDepth = 0.0F;
            float toDepth = 0.0F;
            for (std::size_t i = 0; i < seen.size(); ++i) {
                const GYO::Engine::Math::Vec3& a = seen[i];
                const GYO::Engine::Math::Vec3& b = seen[(i + 1) % seen.size()];
                if ((a.y <= y) == (b.y <= y)) continue;
                const float along = (y - a.y) / (b.y - a.y);
                const float x = a.x + along * (b.x - a.x);
                const float depth = a.z + along * (b.z - a.z);
                if (x < from) {
                    from = x;
                    fromDepth = depth;
                }
                if (x > to) {
                    to = x;
                    toDepth = depth;
                }
            }
            if (from > to) continue;
            const auto [firstColumn, endColumn] = Columns(from, to);
            const float slope = to > from ? (toDepth - fromDepth) / (to - from) : 0.0F;
            for (std::size_t column = firstColumn; column < endColumn; ++column) each(row * across_ + column, fromDepth + (X(column) - from) * slope);
        }
    }

    // Calls each with the index of every square whose ray meets the shape, and how deep it does; asked only where the shape
    // can be.
    template <class Each>
    void Shape(const character::HitShape& shape, const Each& each) const {
        Extent extent;
        Add(extent, shape);
        const auto [firstRow, endRow] = Rows(extent.low.y, extent.high.y);
        const auto [firstColumn, endColumn] = Columns(extent.low.x, extent.high.x);
        for (std::size_t row = firstRow; row < endRow; ++row) {
            for (std::size_t column = firstColumn; column < endColumn; ++column) {
                const GYO::Engine::Math::Vec3 origin = right_ * X(column) + up_ * Y(row) + forward_ * start_;
                if (const auto met = world::CastAt(shape, GYO::Engine::Math::Ray{origin, forward_}, reach_)) each(row * across_ + column, start_ + met->t);
            }
        }
    }

private:
    // A box in the view: across, up and deep.
    struct Extent final {
        GYO::Engine::Math::Vec3 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        GYO::Engine::Math::Vec3 high = -low;
    };
    void Add(Extent& extent, const GYO::Engine::Math::Vec3& point, float around) const;
    void Add(Extent& extent, const character::HitShape& shape) const;

    // Where a point is on the grid (across, up), and how deep.
    [[nodiscard]] GYO::Engine::Math::Vec3 Project(const GYO::Engine::Math::Vec3& p) const {
        return {GYO::Engine::Math::Dot(p, right_), GYO::Engine::Math::Dot(p, up_), GYO::Engine::Math::Dot(p, forward_)};
    }
    [[nodiscard]] float X(const std::size_t column) const { return left_ + (static_cast<float>(column) + 0.5F) * square_; }
    [[nodiscard]] float Y(const std::size_t row) const { return bottom_ + (static_cast<float>(row) + 0.5F) * square_; }
    // The columns, or rows, whose middles lie in [from, to]: the first and one past the last.
    [[nodiscard]] std::pair<std::size_t, std::size_t> Columns(float from, float to) const { return Middles(from - left_, to - left_, across_); }
    [[nodiscard]] std::pair<std::size_t, std::size_t> Rows(float from, float to) const { return Middles(from - bottom_, to - bottom_, upward_); }
    [[nodiscard]] std::pair<std::size_t, std::size_t> Middles(float from, float to, std::size_t count) const;

    float square_ = 0.0F;
    // The view's axes.
    GYO::Engine::Math::Vec3 right_;
    GYO::Engine::Math::Vec3 up_;
    GYO::Engine::Math::Vec3 forward_;
    float left_ = 0.0F;
    float bottom_ = 0.0F;
    std::size_t across_ = 0;
    std::size_t upward_ = 0;
    // The rays start before the nearest thing and end past the farthest, so none starts inside a shape.
    float start_ = 0.0F;
    float reach_ = 0.0F;
};

} // namespace object_fps_pvp::test
