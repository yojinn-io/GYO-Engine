#pragma once

#include "object_fps_pvp/sim/MovementAbility.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"

namespace object_fps_pvp::sim {

// What a body moves with: its character's ability (sim/MovementAbility.hpp) under the world's movement rules
// (sim/MovementRules.hpp). world::FinalMovement gives a player's; nothing keeps it.
struct Movement final {
    float movementSpeed;
    float crouchSpeedScale;
    float jumpSpeed;
    float stepHeight;
    float gravity;
};

// The ability under the rules: the speeds, the jump and the step the character's, the gravity the world's (no value is in both
// yet: a world's damping or a character's gravity scale would be composed here; movement-split declaration 3.2).
[[nodiscard]] Movement MovementOf(const MovementAbility& ability, const MovementRules& rules) noexcept;

[[nodiscard]] float MoveSpeed(const Movement& movement, bool crouched) noexcept;

} // namespace object_fps_pvp::sim
