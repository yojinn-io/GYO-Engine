#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// How far a player reaches a target it uses (E, along its view), metres from the eye: the interaction's rules
// (rules/interaction_rules.json, rule kind "interaction", required) for a target without a reach of its own, and the
// items' on the ground (rules/ground_item_rules.json, rule kind "ground_items", required) for an item lying there. A
// scene object's own reach is the map's (its scene data).
//
//   { "version": 1, "reach": 1.5 }
struct InteractionRules final {
    float reach = 0.0F;
    friend bool operator==(const InteractionRules&, const InteractionRules&) = default;
};

struct GroundItemRules final {
    float reach = 0.0F;
    friend bool operator==(const GroundItemRules&, const GroundItemRules&) = default;
};

// Read a reach table. nullopt with error: not version 1, reach missing or not a finite positive number, or another
// member.
[[nodiscard]] std::optional<InteractionRules> ParseInteractionRules(std::string_view text, std::string& error);
[[nodiscard]] std::optional<GroundItemRules> ParseGroundItemRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
