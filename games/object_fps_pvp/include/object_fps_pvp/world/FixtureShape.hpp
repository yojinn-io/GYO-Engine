#pragma once

// The box a scene's fixture is (world/Fixtures.hpp: the fixtures themselves, and how a scene says them). Apart from the
// scene's reading, for a Client's picture: it shows a fixture by its box alone, whatever it is.

#include "object_fps_pvp/world/SceneSolid.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;

// What the scene says of a fixture's looks (a component of every fixture, whatever it is): a box of `size` (width, height,
// depth) standing on its bottom's centre `at`, turned `yaw` (PlayerBody's yaw), and its picture's color. Not decision data:
// both ends read it from the same scene (the scene digest: its box; the color is the picture's, as a door's).
struct FixtureShape final {
    GYO::Engine::Math::Vec3 at{};
    float yaw = 0.0F;
    GYO::Engine::Math::Vec3 size{1.0F, 1.0F, 1.0F};
    GYO::Engine::Math::Vec3 color{};
};
void HashValue(K::Hasher&, const FixtureShape&);

// The box and where it stands: its centre half its height above `at`, turned about +Y by the yaw (as a target's).
[[nodiscard]] GYO::Engine::Physics3d::Cuboid FixtureBox(const FixtureShape& shape);
[[nodiscard]] GYO::Engine::Transform::Transform FixturePose(const FixtureShape& shape);
[[nodiscard]] SceneSolid FixtureSolid(const FixtureShape& shape);

} // namespace object_fps_pvp::world
