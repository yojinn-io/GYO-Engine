#pragma once

// The outlines the developer console draws over the game (client/DeveloperConsole.hpp): a shape as line segments in the
// world, and such a segment on the HUD's 2D layer. Drawn there, an outline lies over everything the world camera drew
// (a hit shape is inside the body it is of), and its lines are as thick near as far.

#include "object_fps_pvp/character/CharacterRig.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <optional>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

struct WorldLine final {
    GYO::Engine::Math::Vec3 a{};
    GYO::Engine::Math::Vec3 b{};
};

// Adds the outline of a shape at its pose: a box's twelve edges; a ball's three circles; a capsule's two end circles,
// the four lines between them and the two arcs over each end. A BoxSet (a map's walls) adds nothing.
void AddOutline(std::vector<WorldLine>& lines, const GYO::Engine::Physics3d::Shape& shape, const GYO::Engine::Physics3d::Pose& pose);
// ... and of a placed hit shape (what world::CastAt casts at).
void AddOutline(std::vector<WorldLine>& lines, const character::HitShape& shape);

// The part of the line before the world camera's near plane (nearClip metres from the eye), on the HUD camera's 2D plane
// (as PlaceOverhead places a point). None: all of it is behind that plane, or a camera has no picture yet. An end off the
// picture stays where it is, off it.
[[nodiscard]] std::optional<std::pair<GYO::Engine::Math::Vec2, GYO::Engine::Math::Vec2>> PlaceLine(
    const GYO::Engine::Camera::ComputedCamera& world, const GYO::Engine::Transform::GlobalTransform& worldView, float nearClip,
    const GYO::Engine::Camera::ComputedCamera& hud, const GYO::Engine::Transform::GlobalTransform& hudView, WorldLine line);

} // namespace object_fps_pvp::client
