#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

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

// Whether a character's file says a member: the players' and another's differ.
enum class MemberUse : std::uint8_t { Required, Optional, Refused };

struct MovementField final {
    std::string_view name;
    float MovementAbility::*value;
    MemberUse players;
    MemberUse others;
    // The most it may be (none: any).
    std::optional<int> most{};
};

// Every value of the ability, written once: the reader takes these members and the character digest these values. The
// players' character has no step height: how a step feels with the view and the prediction on it is not tried.
inline constexpr auto kMovementFields = std::to_array<MovementField>({
    {"movement_speed", &MovementAbility::movementSpeed, MemberUse::Required, MemberUse::Required},
    {"crouch_speed_scale", &MovementAbility::crouchSpeedScale, MemberUse::Optional, MemberUse::Optional, 1},
    {"jump_speed", &MovementAbility::jumpSpeed, MemberUse::Optional, MemberUse::Optional},
    {"sprint_speed_scale", &MovementAbility::sprintSpeedScale, MemberUse::Optional, MemberUse::Optional, 3},
    {"step_height", &MovementAbility::stepHeight, MemberUse::Refused, MemberUse::Optional},
    {"turn_degrees_per_second", &MovementAbility::turnDegreesPerSecond, MemberUse::Refused, MemberUse::Required},
});

// Reads the movement of a character file (its "movement" member): its mode, how it moves (only "walk" yet), and the
// abilities (kMovementFields). player: whether it is the players' character. nullopt with error when the file does not
// parse, movement is missing, not an object or has a member it does not know, the mode is missing or another, a member it
// needs is missing or one it may not have is there, or a value is not a finite positive number or is above its most.
[[nodiscard]] std::optional<MovementAbility> ParseMovementAbility(std::string_view characterText, bool player, std::string& error);

} // namespace object_fps_pvp::sim
