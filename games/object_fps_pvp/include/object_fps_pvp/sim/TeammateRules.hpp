#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// How the players of a match stand to each other in a fight (a team rule's "teammates" rules, optional: none, they hurt
// each other; safehouse-phase1 declaration S1-J3): the players of a match are one room, one team; without
// friendly fire a player's shot that meets another player takes no HP from it (the shot still meets it). A landing is
// no teammate's doing and hurts as the stage says.
//
//   { "version": 1, "friendly_fire": true }
struct TeammateRules final {
    bool friendlyFire = true;
    friend bool operator==(const TeammateRules&, const TeammateRules&) = default;
};

// Reads the teammate rules. nullopt with error naming the key: not version 1, no friendly_fire or one that is not true
// or false, or a member the rules do not have.
[[nodiscard]] std::optional<TeammateRules> ParseTeammateRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
