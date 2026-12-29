#pragma once

// Where an item put down by a character lands, the one rule for a player's drop (MoveItems) and what a dead monster
// leaves on the ground (DropMonsterLoot).

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/base/Result.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Physics3dError.hpp"

namespace object_fps_pvp::world {

// Where an item lands (inventory-i4-move declaration 4.3.4): drop_distance from the feet of a body of this radius along
// the yaw, facing that way; a wall between (the walls a shot meets, from the feet raised by the radius), a portal's
// doorway (it stays on this side) or the bounds of where the feet are past there -- the arena's, or its portal room's:
// at the feet. Either way its height is the first face below (a wall's top or the floor plane), looked for from that
// raised height down to the kill height; none: the feet's. (From a body in the air it lands on what is below it.) walls: a
// player's, the Walls; a monster's, the Sightlines, for it may stand in a solid of its own.
template <WallsOrSightlines Query>
[[nodiscard]] GYO::Engine::Base::Result<OnGround, GYO::Engine::Physics3d::Physics3dError> DropPlace(const Query& walls, const GameRules& rules,
                                                                                                   const Math::Vec3& feet, float radius, float yaw);

} // namespace object_fps_pvp::world
