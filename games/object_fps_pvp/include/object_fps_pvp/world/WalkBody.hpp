#pragma once

// How a body on legs moves through the arena in one step, whoever steers it (monster-brain declaration 3): the fall, the
// slide along the walls, the step up and what it stands on. A player's StepBody and a monster's walk say where the body
// wants to go; this says where it gets.

#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/GroundPoint.hpp"
#include "object_fps_pvp/world/PortalRooms.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/base/Result.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Physics3dError.hpp"
#include "engine/physics_3d/Shapes.hpp"

namespace object_fps_pvp::world {

// The upright capsule a body is as it moves.
struct WalkShape final {
    float height = 0.0F;
    float radius = 0.0F;
};

// The shape at the origin, and where it is with its feet (its lowest point) at feet.
[[nodiscard]] GYO::Engine::Physics3d::Shape ShapeOf(const WalkShape& shape);
[[nodiscard]] GYO::Engine::Physics3d::Pose PoseAt(const Math::Vec3& feet, const WalkShape& shape);

// The most the feet of a standing body are above what it stands on.
[[nodiscard]] float StandingGap();

// Where a body walks: the arena, and the rooms behind its portals. A walk goes through no doorway by itself: only a player
// does, after its walk (PvpWorld.cpp's GoThrough).
struct WalkGround final {
    const sim::ArenaContent& arena;
    const PortalRooms& rooms;
};

// What a walk keeps from step to step.
struct Walker final {
    Math::Vec3 feet{};
    float verticalVelocity = 0.0F;
    bool grounded = false;
};

// What a body wants of one step.
struct Walk final {
    // How far it goes over the ground.
    sim::GroundPoint displacement{};
    // The upward speed it jumps with, if it stands on the ground (0: it does not jump).
    float jumpSpeed = 0.0F;
    float gravity = 0.0F;
    // The highest step it walks up (0: none). Its round foot slides up an edge well below its radius without it.
    float stepHeight = 0.0F;
};

// Moves walker by one step of seconds (above 0). Gives the downward speed it landed at in this step (0: it did not land).
//
// With a step height, a body on the ground that is held back is tried again from higher up, as Jolt's CharacterVirtual
// does (WalkStairs): up, forward, down. It is taken when it got farther and what it came down on is no higher than the
// step height above the ground under the body's middle. The ground under the middle stays the lower one until the middle
// is over the edge, so a higher step is not climbed a little at a time, and nothing of a climb has to be kept between the
// steps. On the way up the round foot leans on the edge, which counts as standing.
[[nodiscard]] GYO::Engine::Base::Result<float, GYO::Engine::Physics3d::Physics3dError> WalkBody(const Walls& walls, const WalkGround& on,
                                                                                              const WalkShape& shape, Walker& walker, const Walk& walk,
                                                                                              double seconds);

} // namespace object_fps_pvp::world
