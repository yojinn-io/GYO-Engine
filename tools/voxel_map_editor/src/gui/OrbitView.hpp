#pragma once

// The preview's camera: turning about a point (master's OrbitCamera, framework/src/PreviewCamera.cpp): yaw about +Y,
// then pitch about +X (positive looks down), distance back from target along the view. Left-handed, +Z forward
// (docs/architecture/math.md), as the camera Module's projections.

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/transform/Transform.hpp"

namespace voxel_map_editor::gui {

struct OrbitView final {
    GYO::Engine::Math::Vec3 target{};
    float yaw = 0.6F;
    float pitch = 0.7F;
    float distance = 10.0F;
    float verticalFov = 0.9F;
};

// Pitch stops short of straight up or down.
inline constexpr float kMaxPitch = 1.5F;

[[nodiscard]] GYO::Engine::Transform::Transform TransformOf(const OrbitView& view) noexcept;
// Near and far follow the distance (master's: 1% and ten times).
[[nodiscard]] GYO::Engine::Camera::PerspectiveProjection ProjectionOf(const OrbitView& view) noexcept;

// Turns by the angles; pitch is clamped to kMaxPitch.
void Turn(OrbitView& view, float yaw, float pitch) noexcept;
// Moves the target along the view's right and up so the point under the mouse follows it: delta in pixels of a
// viewport height pixels tall.
void Pan(OrbitView& view, GYO::Engine::Math::Vec2 delta, float height) noexcept;

} // namespace voxel_map_editor::gui
