#pragma once

// Several of a scene's props as the one collider they are (world/Props.hpp).

#include "engine/physics_3d/Shapes.hpp"

namespace object_fps_pvp::world {

struct PropGroup final {
    GYO::Engine::Physics3d::BoxSet boxes;
    GYO::Engine::Physics3d::Pose pose{};
};

} // namespace object_fps_pvp::world
