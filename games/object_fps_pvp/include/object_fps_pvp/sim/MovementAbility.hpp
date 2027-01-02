#pragma once

namespace object_fps_pvp::sim {

// What a character's legs can do (its character.json's movement). A member the file leaves out is what it cannot do:
// nothing stands in for it, so a new member of the players' never comes to the others unsaid.
struct MovementAbility final {
    // How far it walks in a second.
    float movementSpeed = 0.0F;
    // At what scale of that it walks crouched (0: it does not crouch), and once there is a sprint, sprints (read and
    // compared, but nothing acts with it yet).
    float crouchSpeedScale = 0.0F;
    // The upward speed it jumps with (0: it does not jump). How high that goes is the world's gravity's
    // (sim/MovementRules.hpp): h = jump_speed^2 / (2 g).
    float jumpSpeed = 0.0F;
    float sprintSpeedScale = 1.0F;
    // The highest step it walks up (0: none).
    float stepHeight = 0.0F;
    // How fast it turns to where it goes. The players' turns with the view, at once.
    float turnDegreesPerSecond = 0.0F;
    friend bool operator==(const MovementAbility&, const MovementAbility&) = default;
};

} // namespace object_fps_pvp::sim
