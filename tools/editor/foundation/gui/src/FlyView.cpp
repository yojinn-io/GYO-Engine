#include "editor/foundation/gui/FlyView.hpp"

#include "engine/math/linear/Quaternion.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace editor::gui {
namespace {

namespace Math = GYO::Engine::Math;

// Closer than this a small thing fills the view.
constexpr float kNearestAim = 2.0F;
// No map is larger, in metres.
constexpr double kFarthest = 1e6;

Math::Quaternion RotationOf(const FlyView& view) noexcept {
    return Math::Multiply(Math::MakeQuaternionFromAxisAngle({0, 1, 0}, view.yaw), Math::MakeQuaternionFromAxisAngle({1, 0, 0}, view.pitch));
}

} // namespace

GYO::Engine::Transform::Transform TransformOf(const FlyView& view) noexcept {
    GYO::Engine::Transform::Transform transform;
    transform.rotation = RotationOf(view);
    transform.translation = view.eye;
    return transform;
}

GYO::Engine::Camera::PerspectiveProjection Projection() noexcept {
    return {.verticalFov = 0.9F, .nearClip = 0.1F, .farClip = 1000.0F};
}

FlyView ViewOf(const LastView& last) noexcept {
    const auto at = [&](const std::size_t axis) { return static_cast<float>(std::clamp(last.eye[axis], -kFarthest, kFarthest)); };
    FlyView view{{at(0), at(1), at(2)}, 0, 0};
    const auto angle = [](const double number) { return static_cast<float>(std::remainder(number, 2 * std::numbers::pi)); };
    Turn(view, angle(last.yaw), angle(last.pitch));
    return view;
}

void Turn(FlyView& view, const float yaw, const float pitch) noexcept {
    view.yaw = std::remainder(view.yaw + yaw, 2.0F * Math::Pi);
    view.pitch = std::clamp(view.pitch + pitch, -kMaxPitch, kMaxPitch);
}

void Fly(FlyView& view, const Math::Vec3 by) noexcept {
    view.eye = view.eye + Math::Rotate(RotationOf(view), by);
}

void Orbit(FlyView& view, const Math::Vec3 around, const float yaw, const float pitch) noexcept {
    const Math::Quaternion before = RotationOf(view);
    // The eye's place as the view sees it, which the turn does not change.
    const Math::Vec3 seen = Math::Rotate(Math::Conjugate(before), view.eye - around);
    Turn(view, yaw, pitch);
    view.eye = around + Math::Rotate(RotationOf(view), seen);
}

void Zoom(FlyView& view, const Math::Vec3 about, const float part) noexcept { view.eye = about + (view.eye - about) * part; }

bool Sees(const FlyView& view, const Math::Vec3 point, const float aspect) noexcept {
    const Math::Vec3 seen = Math::Rotate(Math::Conjugate(RotationOf(view)), point - view.eye);
    const float high = seen.z * std::tan(Projection().verticalFov / 2);
    return seen.z > Projection().nearClip && std::abs(seen.y) <= high && std::abs(seen.x) <= high * aspect;
}

float AwayToSee(const float radius, const float aspect) noexcept {
    const float upright = Projection().verticalFov / 2;
    const float narrowest = std::min(upright, std::atan(std::tan(upright) * aspect));
    return std::max(radius / std::sin(narrowest), kNearestAim);
}

void Aim(FlyView& view, const Math::Vec3 center, const float radius, const float aspect) noexcept {
    view.eye = center - Math::Rotate(RotationOf(view), {0, 0, 1}) * AwayToSee(radius, aspect);
}

} // namespace editor::gui
