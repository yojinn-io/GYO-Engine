#pragma once

// The outlines the developer console draws over the game (client/DeveloperConsole.hpp): a shape as line segments in the
// world, and such a segment on the HUD's 2D layer. Drawn there, an outline lies over everything the world camera drew
// (a hit shape is inside the body it is of), and its lines are as thick near as far.

#include "object_fps_pvp/character/CharacterRig.hpp"

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"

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

// The part of the line between the world camera's near and far planes, on the HUD camera's 2D plane. clipFromWorld: the
// world camera's (Camera::CameraView); hudFromClip: the inverse of the HUD camera's. Both cameras show the whole window.
// None: no part of it is between the planes. An end off the picture's sides stays where it is, off it.
[[nodiscard]] std::optional<std::pair<GYO::Engine::Math::Vec2, GYO::Engine::Math::Vec2>> PlaceLine(const GYO::Engine::Math::Matrix4& clipFromWorld,
                                                                                               const GYO::Engine::Math::Matrix4& hudFromClip,
                                                                                               const WorldLine& line);

} // namespace object_fps_pvp::client
