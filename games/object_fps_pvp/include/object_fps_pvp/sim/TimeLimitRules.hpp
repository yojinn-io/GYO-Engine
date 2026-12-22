#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// How long a leg is played (a stage's "time_limit" rules, optional: none, no limit; pvp-extraction-loop declaration
// 2.2): counted from the start of the match on that leg (MatchInfo::startTick; the next leg counts anew). A player still
// there when it is over has failed (world/RoundEnd.hpp).
//
//   { "version": 1, "seconds": 900 }
struct TimeLimitRules final {
    std::optional<double> seconds;
    friend bool operator==(const TimeLimitRules&, const TimeLimitRules&) = default;
};

// Reads the time limit rules. nullopt with error naming the key: not version 1, no seconds or one that is not a finite
// positive number, or a member the rules do not have.
[[nodiscard]] std::optional<TimeLimitRules> ParseTimeLimitRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
