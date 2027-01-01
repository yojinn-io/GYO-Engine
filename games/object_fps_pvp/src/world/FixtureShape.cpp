#include "object_fps_pvp/world/FixtureShape.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"

#include "engine/math/linear/Quaternion.hpp"

namespace object_fps_pvp::world {

namespace Math = GYO::Engine::Math;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

void HashValue(K::Hasher& h, const FixtureShape& v) {
    for (const float value : {v.at.x, v.at.y, v.at.z, v.yaw, v.size.x, v.size.y, v.size.z}) HashValue(h, value);
}

P::Cuboid FixtureBox(const FixtureShape& shape) { return P::Cuboid{shape.size * 0.5F}; }

namespace {

// The box's middle, from the place it stands on.
Math::Vec3 Middle(const FixtureShape& shape) { return {0.0F, 0.5F * shape.size.y, 0.0F}; }

} // namespace

T::Transform FixturePose(const FixtureShape& shape) {
    T::Transform pose;
    pose.translation = shape.at + Middle(shape);
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection), as a target's.
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, shape.yaw);
    return pose;
}

SceneSolid FixtureSolid(const FixtureShape& shape) { return SolidBox({{shape.at, shape.yaw}}, Middle(shape), FixtureBox(shape)); }

} // namespace object_fps_pvp::world
