#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// How the players of a match set off at a deploy gate (a team rule's "departure" rules, optional: none, together;
// cutscene product-deploy-shot declaration J21): together, a player's E at the gate only says it is ready, and the
// players set off as one when every connected one has (each of them then departs, at the same step); not together
// (each), a player's E at the gate sets that player off alone, and the others play on.
//
//   { "version": 1, "together": true }
struct DepartureRules final {
    bool together = true;
    friend bool operator==(const DepartureRules&, const DepartureRules&) = default;
};

// Reads the departure rules. nullopt with error naming the key: not version 1, no together or one that is not true or
// false, or a member the rules do not have.
[[nodiscard]] std::optional<DepartureRules> ParseDepartureRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
