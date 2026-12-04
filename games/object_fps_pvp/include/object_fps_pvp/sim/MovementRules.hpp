#pragma once

#include "object_fps_pvp/sim/MovementAbility.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// The world's movement rules (rules/movement_rules.json, version 4; rule kind "movement"): what every body in the
// world is under -- its gravity -- and whether holding the jump key jumps again on every landing (hold_jump). What a
// body can do is its character's (sim/MovementAbility.hpp); its shape too (sim/BodySize.hpp).
struct MovementRules final {
    float gravity = 18.0F;
    bool holdJump = false;
    friend bool operator==(const MovementRules&, const MovementRules&) = default;
};

// Reads the movement rules. nullopt with error: not version 4, a member it does not know (the speeds and the jump are
// the character's), gravity (optional) not a finite positive number, hold_jump missing or not a boolean.
[[nodiscard]] std::optional<MovementRules> ParseMovementRules(std::string_view text, std::string& error);

// What a body moves with: its character's ability under the world's rules (world::FinalMovement gives a player's).
struct Movement final {
    float movementSpeed = 0.0F;
    float crouchSpeedScale = 0.0F;
    float jumpSpeed = 0.0F;
    float gravity = 0.0F;
    friend bool operator==(const Movement&, const Movement&) = default;
};

// The ability under the rules: the speeds and the jump the character's, the gravity the world's (no value is in both
// yet: a world's damping or a character's gravity scale would be composed here; declaration 3.2).
[[nodiscard]] Movement MovementOf(const MovementAbility& ability, const MovementRules& rules) noexcept;

[[nodiscard]] float MoveSpeed(const Movement& movement, bool crouched) noexcept;

// Whether a step asks to jump: the key pressed since the last step, or, with hold_jump, held (a body on the ground then
// jumps again as soon as it lands). The step's input carries the answer as its jump press (PlayerInput::jump).
[[nodiscard]] constexpr bool StepJumps(const bool pressed, const bool held, const MovementRules& rules) noexcept {
    return pressed || (rules.holdJump && held);
}

// One step of the fall: the analytic constant acceleration (y + v t - g t^2 / 2, v - g t), so a jump reaches exactly
// jump_speed^2 / (2 g) whatever the step length. A floor plane (when the arena has one) stops it; impact is the downward
// speed it is stopped at (0 when it is not stopped).
struct VerticalStep final {
    float y = 0.0F;
    float velocity = 0.0F;
    float impact = 0.0F;
};
[[nodiscard]] VerticalStep Fall(float y, float velocity, float gravity, double seconds, std::optional<float> floor) noexcept;

} // namespace object_fps_pvp::sim
