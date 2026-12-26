#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// Whether the players are hurt on a stage (a stage's "harm" rules, optional: none, they are; safehouse-phase1
// declaration S1-J2): not hurt (a safehouse), a landing takes no HP and a shot that meets a player takes none (the shot
// still meets it). A player whose feet go below the arena's kill height dies all the same (that is the map's outside,
// not a hurt), and the targets break as before (they are not players).
//
//   { "version": 1, "players_take_damage": true }
struct HarmRules final {
    bool playersTakeDamage = true;
    friend bool operator==(const HarmRules&, const HarmRules&) = default;
};

// Reads the harm rules. nullopt with error naming the key: not version 1, no players_take_damage or one that is not true
// or false, or a member the rules do not have.
[[nodiscard]] std::optional<HarmRules> ParseHarmRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
