#pragma once

// The preview's camera turning about a point (master's OrbitCamera, framework/src/PreviewCamera.cpp): yaw about +Y,
// then pitch about +X (positive looks down), distance back from target along the view. Left-handed, +Z forward
// (docs/architecture/math.md), as the camera Module's projections.

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/transform/Transform.hpp"

namespace model_viewer::gui {

struct OrbitView final {
    GYO::Engine::Math::Vec3 target{};
    // From before the model: its front looks along +Z.
    float yaw = 0.6F + GYO::Engine::Math::Pi;
    float pitch = 0.4F;
    float distance = 3.0F;
    float verticalFov = 0.9F;
};

[[nodiscard]] GYO::Engine::Transform::Transform TransformOf(const OrbitView& view) noexcept;
// Near and far follow the distance (master's: 1% and ten times).
[[nodiscard]] GYO::Engine::Camera::PerspectiveProjection ProjectionOf(const OrbitView& view) noexcept;
// Turns by the angles; pitch stops short of straight up or down.
void Turn(OrbitView& view, float yaw, float pitch) noexcept;
// Moves nearer (notches above 0) or farther, by a tenth of the distance a notch.
void Zoom(OrbitView& view, float notches) noexcept;

} // namespace model_viewer::gui
