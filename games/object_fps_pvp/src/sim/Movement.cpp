#include "object_fps_pvp/sim/Movement.hpp"

namespace object_fps_pvp::sim {

Movement MovementOf(const MovementAbility& ability, const MovementRules& rules) noexcept {
    return Movement{.movementSpeed = ability.movementSpeed,
                    .crouchSpeedScale = ability.crouchSpeedScale,
                    .jumpSpeed = ability.jumpSpeed,
                    .stepHeight = ability.stepHeight,
                    .gravity = rules.gravity};
}

float MoveSpeed(const Movement& movement, const bool crouched) noexcept {
    return crouched ? movement.movementSpeed * movement.crouchSpeedScale : movement.movementSpeed;
}

} // namespace object_fps_pvp::sim
