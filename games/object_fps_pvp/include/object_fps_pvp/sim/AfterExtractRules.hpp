#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// What a player whose round is over does on a leg that takes the carried items (a team rule's "after_extract" rules,
// optional: none, leave; pvp-extraction-loop declaration 2.5):
//
//   Leave   it leaves the match; the others play on;
//   Wait    it stays connected, watching nothing but its last view, until no connected player is still playing: the leg is
//           over then and the match moves on to the next one with them.
enum class AfterExtract : std::uint8_t { Leave = 0, Wait = 1 };

//   { "version": 1, "after": "leave" | "wait" }
struct AfterExtractRules final {
    AfterExtract after = AfterExtract::Leave;
    [[nodiscard]] bool Waits() const noexcept { return after == AfterExtract::Wait; }
    friend bool operator==(const AfterExtractRules&, const AfterExtractRules&) = default;
};

// Reads the rules. nullopt with error naming the key: not version 1, no after or one that is neither, or a member the
// rules do not have.
[[nodiscard]] std::optional<AfterExtractRules> ParseAfterExtractRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
