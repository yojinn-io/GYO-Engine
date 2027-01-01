#pragma once

// The space a scene's object keeps bodies out of. Its kind says it once, from the shape the World's collider is made of,
// so that where monsters can walk (world/NavSettings.hpp) is worked out from what really stops them.

#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"

#include <utility>
#include <vector>

namespace object_fps_pvp::world {

struct SceneSolid final {
    struct Pose final {
        GYO::Engine::Math::Vec3 at{};
        // About +Y, in radians, as the scene writes it.
        float yaw = 0.0F;
    };
    // Every place it may stand in: a door's leaf has two.
    std::vector<Pose> poses;
    // In its own space, before it is turned: every machine then writes the same numbers, with no sine in them.
    std::vector<GYO::Engine::Math::Aabb> boxes;
};

// One box about middle, in the object's own space.
[[nodiscard]] inline SceneSolid SolidBox(std::vector<SceneSolid::Pose> poses, const GYO::Engine::Math::Vec3& middle,
                                         const GYO::Engine::Physics3d::Cuboid& box) {
    return {.poses = std::move(poses), .boxes = {{middle - box.halfExtents, middle + box.halfExtents}}};
}

} // namespace object_fps_pvp::world
