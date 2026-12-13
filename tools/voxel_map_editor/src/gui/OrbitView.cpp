#include "gui/OrbitView.hpp"

#include "engine/math/linear/Quaternion.hpp"

#include <algorithm>
#include <cmath>

namespace voxel_map_editor::gui {
namespace {

namespace Math = GYO::Engine::Math;

Math::Quaternion RotationOf(const OrbitView& view) noexcept {
    return Math::Multiply(Math::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, view.yaw),
                          Math::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, view.pitch));
}

} // namespace

GYO::Engine::Transform::Transform TransformOf(const OrbitView& view) noexcept {
    GYO::Engine::Transform::Transform transform;
    transform.rotation = RotationOf(view);
    transform.translation = view.target - Math::Rotate(transform.rotation, {0.0F, 0.0F, 1.0F}) * view.distance;
    return transform;
}

GYO::Engine::Camera::PerspectiveProjection ProjectionOf(const OrbitView& view) noexcept {
    GYO::Engine::Camera::PerspectiveProjection projection;
    projection.verticalFov = view.verticalFov;
    projection.nearClip = std::max(view.distance * 0.01F, 0.001F);
    projection.farClip = std::max(view.distance * 10.0F, 1.0F);
    return projection;
}

void Turn(OrbitView& view, const float yaw, const float pitch) noexcept {
    view.yaw += yaw;
    view.pitch = std::clamp(view.pitch + pitch, -kMaxPitch, kMaxPitch);
}

void Pan(OrbitView& view, const Math::Vec2 delta, const float height) noexcept {
    const Math::Quaternion rotation = RotationOf(view);
    const Math::Vec3 right = Math::Rotate(rotation, {1.0F, 0.0F, 0.0F});
    const Math::Vec3 up = Math::Rotate(rotation, {0.0F, 1.0F, 0.0F});
    const float perPixel = 2.0F * view.distance * std::tan(view.verticalFov * 0.5F) / std::max(height, 1.0F);
    view.target = view.target - right * (delta.x * perPixel) + up * (delta.y * perPixel);
}

} // namespace voxel_map_editor::gui
