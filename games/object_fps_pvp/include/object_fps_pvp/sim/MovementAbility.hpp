#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// What a character's legs can do (its character.json's movement): how fast it walks,
// at what scale of that it walks crouched (and, once there is a sprint, sprints), and the upward speed it jumps with.
// How high that jump goes is the world's gravity's (sim/MovementRules.hpp): h = jump_speed^2 / (2 g). The defaults
// are the shipped character's: 4.64758 reaches 0.6 m under the shipped gravity of 18.
struct MovementAbility final {
    float movementSpeed = 3.0F;
    float crouchSpeedScale = 0.5F;
    float jumpSpeed = 4.64758F;
    // Read and compared, but nothing acts with it yet: there is no sprint.
    float sprintSpeedScale = 1.0F;
    friend bool operator==(const MovementAbility&, const MovementAbility&) = default;
};

// Reads the movement of a character file (its "movement" member): its mode, how it moves (only "walk" yet), and the
// abilities (one absent: the default). nullopt with error when the file does not parse, movement is missing, not an
// object or has a member it does not know, the mode is missing or another, a value is not a finite positive number, the
// crouch speed scale is above 1 or the sprint speed scale above 3.
[[nodiscard]] std::optional<MovementAbility> ParseMovementAbility(std::string_view characterText, std::string& error);

} // namespace object_fps_pvp::sim
