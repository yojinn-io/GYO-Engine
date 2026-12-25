#include "ViewGrid.hpp"

#include "engine/base/Assert.hpp"

#include <cmath>
#include <numbers>

namespace object_fps_pvp::test {

namespace Math = GYO::Engine::Math;

namespace {

// How far before the nearest thing a ray starts, and past the farthest one it ends.
constexpr float kDepthMargin = 1.0F;

} // namespace

ViewGrid::ViewGrid(const ViewAngles view, const float square, const std::span<const Math::Vec3> points,
                   const std::span<const character::HitShape> shapes, const float around)
    : square_(square) {
    GYO_ASSERT(!(points.empty() && shapes.empty()) && "a grid is over something");
    const float yaw = view.yaw * std::numbers::pi_v<float> / 180.0F;
    const float down = view.down * std::numbers::pi_v<float> / 180.0F;
    forward_ = {std::sin(yaw) * std::cos(down), -std::sin(down), std::cos(yaw) * std::cos(down)};
    right_ = {std::cos(yaw), 0.0F, -std::sin(yaw)};
    up_ = Math::Cross(forward_, right_);

    Extent all;
    for (const Math::Vec3& p : points) Add(all, p, around);
    for (const character::HitShape& shape : shapes) Add(all, shape);
    left_ = all.low.x;
    bottom_ = all.low.y;
    across_ = static_cast<std::size_t>(std::ceil((all.high.x - all.low.x) / square_)) + 1;
    upward_ = static_cast<std::size_t>(std::ceil((all.high.y - all.low.y) / square_)) + 1;
    start_ = all.low.z - kDepthMargin;
    reach_ = all.high.z + kDepthMargin - start_;
}

void ViewGrid::Add(Extent& extent, const Math::Vec3& point, const float around) const {
    const Math::Vec3 p = Project(point);
    extent.low = {std::min(extent.low.x, p.x - around), std::min(extent.low.y, p.y - around), std::min(extent.low.z, p.z - around)};
    extent.high = {std::max(extent.high.x, p.x + around), std::max(extent.high.y, p.y + around), std::max(extent.high.z, p.z + around)};
}

void ViewGrid::Add(Extent& extent, const character::HitShape& shape) const {
    const float around = shape.box ? Math::Length(shape.box->half) : shape.radius;
    Add(extent, shape.a, around);
    Add(extent, shape.b, around);
}

std::pair<std::size_t, std::size_t> ViewGrid::Middles(const float from, const float to, const std::size_t count) const {
    const auto within = [count](const float at) { return static_cast<std::size_t>(std::clamp(at, 0.0F, static_cast<float>(count))); };
    const std::size_t first = within(std::ceil(from / square_ - 0.5F));
    return {first, std::max(first, within(std::floor(to / square_ - 0.5F) + 1.0F))};
}

} // namespace object_fps_pvp::test
