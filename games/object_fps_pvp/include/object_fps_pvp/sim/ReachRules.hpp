#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// How far a player reaches a target it uses (E, along its view), metres from the eye: the interaction's rules
// (rules/interaction_rules.json, rule kind "interaction", required) for a target without a reach of its own, and the
// items' on the ground (rules/ground_item_rules.json, rule kind "ground_items", required) for an item lying there. A
// scene object's own reach is the map's (its scene data). The ground items' table also says how far before a player an
// item it drops lands (drop_distance, metres from its feet along its facing; inventory-i4-move declaration 4.3.4).
//
//   interaction_rules.json   { "version": 1, "reach": 1.5 }
//   ground_item_rules.json   { "version": 2, "reach": 2.0, "drop_distance": 0.6 }
struct InteractionRules final {
    float reach = 0.0F;
    friend bool operator==(const InteractionRules&, const InteractionRules&) = default;
};

struct GroundItemRules final {
    float reach = 0.0F;
    float dropDistance = 0.0F;
    friend bool operator==(const GroundItemRules&, const GroundItemRules&) = default;
};

// Read a table. nullopt with error: not its version (the interaction's 1, the ground items' 2), a member missing or not
// a finite positive number, or another member.
[[nodiscard]] std::optional<InteractionRules> ParseInteractionRules(std::string_view text, std::string& error);
[[nodiscard]] std::optional<GroundItemRules> ParseGroundItemRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
