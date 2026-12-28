#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// What the players may do on a stage (a stage's "player_actions" rules, optional: none, all of it; pvp-stage-item-rules
// declaration 2.6). dropAndTakeItems: items go onto the ground and come off it, and a container, a corpse or a chest is
// searched. fireGuns: a weapon with a magazine fires, or clicks on an empty one; the fists punch either way, and a reload
// is neither's. Where the items come from is the entry rules' (sim/EntryRules.hpp).
//
//   { "version": 1, "drop_and_take_items": true, "fire_guns": true }
struct PlayerActionRules final {
    bool dropAndTakeItems = true;
    bool fireGuns = true;
    friend bool operator==(const PlayerActionRules&, const PlayerActionRules&) = default;
};

// Reads the player action rules. nullopt with error naming the key: not version 1, one of the two missing or not true or
// false, or a member the rules do not have.
[[nodiscard]] std::optional<PlayerActionRules> ParsePlayerActionRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
