#include "gui/OrbitView.hpp"

#include "engine/math/linear/Quaternion.hpp"

#include <algorithm>

namespace model_viewer::gui {
namespace {

namespace Math = GYO::Engine::Math;

constexpr float kMaxPitch = 1.5F;
constexpr float kZoomPerNotch = 0.1F;
constexpr float kMinDistance = 0.01F;

} // namespace

GYO::Engine::Transform::Transform TransformOf(const OrbitView& view) noexcept {
    GYO::Engine::Transform::Transform transform;
    transform.rotation = Math::Multiply(Math::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, view.yaw),
                                        Math::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, view.pitch));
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

void Zoom(OrbitView& view, const float notches) noexcept {
    view.distance = std::max(view.distance * (1.0F - kZoomPerNotch * notches), kMinDistance);
}

} // namespace model_viewer::gui
