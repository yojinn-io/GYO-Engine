#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// Whether the Match judges a shot where its shooter saw the bodies ("lag_compensation" rules, optional: none, it judges
// them where they are now; pvp-lag-compensation declaration 3.7), and how far back in time at most. A longer time lets a
// player of a higher latency hit what it sees, and lets it, or one that lies about what it saw, hit for as long a body
// that has gone behind a wall since.
//
//   { "version": 1, "max_rewind_ms": 300 }
struct LagCompensationRules final {
    std::optional<std::uint32_t> maxRewindMs;
    friend bool operator==(const LagCompensationRules&, const LagCompensationRules&) = default;
};

inline constexpr std::uint32_t kLongestRewindMs = 1000;

// Reads the lag compensation rules. nullopt with error naming the key: not version 1, no max_rewind_ms or one that is not
// a whole number from 1 to kLongestRewindMs (to go back by none, no layer names the rules), or a member the rules do not
// have.
[[nodiscard]] std::optional<LagCompensationRules> ParseLagCompensationRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
