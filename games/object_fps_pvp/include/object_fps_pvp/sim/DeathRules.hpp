#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// Where a dead player's items go (the death rules' items.on_death).
enum class ItemsOnDeath : std::uint8_t {
    Keep,    // "keep": they stay on the player, who has them again after respawning
    Corpse,  // "corpse": they go to a corpse left where the player died
};

// Where the items of a player who leaves the match go (items.on_departure), unless the player set off with them at
// the end of a round (those leave with the player).
enum class ItemsOnDeparture : std::uint8_t {
    Remove,  // "remove": they leave the World with the player
    Corpse,  // "corpse": they go to a corpse left where the player was
};

// What follows a player's death (rules/death_rules.json and the stages' own, version 2; rule kind "death", required;
// inventory-i1 declaration 2.6, inventory-i4-death declaration 4.1): after_death holds one way, and the game knows
// one, respawn after seconds; items says where the items go at a death and at a departure:
//
//   { "version": 2, "after_death": { "respawn": { "seconds": 3 } },
//     "items": { "on_death": "keep", "on_departure": "corpse" } }
struct DeathRules final {
    double respawnSeconds = 0.0;
    ItemsOnDeath onDeath = ItemsOnDeath::Keep;
    ItemsOnDeparture onDeparture = ItemsOnDeparture::Remove;
    friend bool operator==(const DeathRules&, const DeathRules&) = default;
};

// Reads the death rules. nullopt with error: not version 2, a member it does not know (at the top or in items),
// after_death not an object or naming no way or more than one, a way the game does not know, respawn's seconds not a
// finite positive number, or items missing, either of its members missing or a value it does not know.
[[nodiscard]] std::optional<DeathRules> ParseDeathRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
