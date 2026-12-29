#pragma once

#include "editor/foundation/Settings.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/transform/Transform.hpp"

// The camera of a workspace's 3D view: an eye that flies. Left-handed, +Z forward (docs/architecture/math.md): yaw
// about +Y, then pitch about +X, down when positive.
namespace editor::gui {

struct FlyView final {
    GYO::Engine::Math::Vec3 eye{};
    float yaw = 0;
    float pitch = 0;
};

// Pitch stops short of straight up or down.
inline constexpr float kMaxPitch = 1.5F;

[[nodiscard]] GYO::Engine::Transform::Transform TransformOf(const FlyView& view) noexcept;
[[nodiscard]] GYO::Engine::Camera::PerspectiveProjection Projection() noexcept;

// The camera a project was left with, whatever the file says it was.
[[nodiscard]] FlyView ViewOf(const LastView& last) noexcept;

// Turns the head by the angles.
void Turn(FlyView& view, float yaw, float pitch) noexcept;
// Moves the eye along the view's own right, up and forward, in metres.
void Fly(FlyView& view, GYO::Engine::Math::Vec3 by) noexcept;
// Turns about a point, which stays where it is on the screen.
void Orbit(FlyView& view, GYO::Engine::Math::Vec3 around, float yaw, float pitch) noexcept;
// Brings the eye to this part of its way from a point, which stays where it is on the screen.
void Zoom(FlyView& view, GYO::Engine::Math::Vec3 about, float part) noexcept;
// aspect, here and below: the view's width over its height.
[[nodiscard]] bool Sees(const FlyView& view, GYO::Engine::Math::Vec3 point, float aspect) noexcept;
// From how far all of a ball is seen.
[[nodiscard]] float AwayToSee(float radius, float aspect) noexcept;
// Moves the eye, its direction kept, to see all of a thing in the middle.
void Aim(FlyView& view, GYO::Engine::Math::Vec3 center, float radius, float aspect) noexcept;

} // namespace editor::gui
