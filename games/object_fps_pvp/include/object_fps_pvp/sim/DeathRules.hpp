#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// What follows a player's death (rules/death_rules.json, version 1; a mode's "death" rules, required; inventory-i1
// declaration 2.6): after_death holds one way, and the game knows one, respawn after seconds:
//
//   { "version": 1, "after_death": { "respawn": { "seconds": 3 } } }
struct DeathRules final {
    double respawnSeconds = 0.0;
    friend bool operator==(const DeathRules&, const DeathRules&) = default;
};

// Reads the death rules. nullopt with error: not version 1, after_death not an object or naming no way or more than
// one, a way the game does not know, or respawn's seconds not a finite positive number.
[[nodiscard]] std::optional<DeathRules> ParseDeathRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
