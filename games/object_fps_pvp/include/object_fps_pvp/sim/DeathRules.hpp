#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// Where a dead player's items go (the death rules' items.on_death). A player who leaves the match by itself (it left,
// or it refused to come back) dies as well, by the same rule, but is not respawned: what it keeps leaves with it.
enum class ItemsOnDeath : std::uint8_t {
    Keep,    // "keep": they stay on the player, who has them again after respawning
    Corpse,  // "corpse": they go to a corpse left where the player died
};

// What follows a player's death, after the seconds its rules give (the death rules' after_death).
enum class AfterDeath : std::uint8_t {
    Respawn,  // "respawn": the player reappears
    End,      // "end": the player's game ends, failed (world/RoundEnd.hpp)
};

// What follows a player's death (rules/death_rules.json and the stages' own, version 3; rule kind "death", required;
// inventory-i1 declaration 2.6, inventory-i4-death declaration 4.1): after_death holds one way, respawn or
// end, after seconds; a respawn also says whether the magazines the player holds are full again (pvp-stage-item-rules
// declaration 8.3; version 2: they were but on a stage that wears the save's items); items says where the items go at a
// death:
//
//   { "version": 3, "after_death": { "respawn": { "seconds": 3, "refill_magazines": true } }, "items": { "on_death": "keep" } }
//   { "version": 3, "after_death": { "end": { "seconds": 3 } }, "items": { "on_death": "corpse" } }
struct DeathRules final {
    AfterDeath after = AfterDeath::Respawn;
    // For a respawn, shorter than a Client takes to see the death and stop its controls (its latency to the Match and
    // its lead over it: about 0.10 s with none to 0.33 s at 8 steps each way, measured once its lead had settled), the
    // new life still takes the last controls of the old one: it does not face its spawn.
    double afterSeconds = 0.0;
    // Respawn alone; end: false.
    bool refillMagazines = false;
    ItemsOnDeath onDeath = ItemsOnDeath::Keep;
    friend bool operator==(const DeathRules&, const DeathRules&) = default;
};

// Reads the death rules. nullopt with error: not version 3, a member it does not know (at the top, in the way
// or in items), after_death not an object or naming no way or more than one, a way the game does not know, the way's seconds not a
// finite positive number, a respawn's refill_magazines missing or not true or false, or items missing, on_death missing or a value it does not know.
[[nodiscard]] std::optional<DeathRules> ParseDeathRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
