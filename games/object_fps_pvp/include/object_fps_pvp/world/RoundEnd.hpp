#pragma once

// How a player's round ends (pvp-extraction-loop declaration 2.1): it extracts -- it uses an extraction point of the
// arena's scene (E, at once: no channel) and takes out what it carries -- or it fails and takes out nothing: it died
// where the death rules end the round, or it was still there when the leg's time limit was over. The result is a fact on
// the player (RoundOver), once, written in the step it happened:
//
//   FixedUpdate/PostUpdate JudgeRounds  the authority, after JudgeInteractions: extracted first, so a player that uses a
//                                       point in the limit's last step is out
//
// What follows is each authority's: the Match settles the player in the same frame (EndLeg writes its EndRound,
// SettleRounds sends its CarriedOut); a Local World ends nothing itself, its Client reads the fact.

#include "object_fps_pvp/world/Components.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace object_fps_pvp::world {

namespace O = GYO::Engine::Orchestration;

enum class RoundResult : std::uint8_t { Extracted = 0, Failed = 1 };

// The player's round is over: how, and since which step. Decision data, never rolled back; not replicated (the Match
// settles the player in the frame it is written: its Client learns the result from its CarriedOut).
struct RoundOver final {
    RoundResult result = RoundResult::Extracted;
    std::uint64_t tick = 0;
    friend bool operator==(const RoundOver&, const RoundOver&) = default;
};
void HashValue(K::Hasher&, const RoundOver&);

// The first step after the leg's time limit (the time limit rules' seconds from the start of the match on this leg):
// who is still there then has failed. None: no limit, or the match has not started. Both ends count it from what they
// have (the rules, MatchInfo), so nothing of it is sent.
[[nodiscard]] std::optional<std::uint64_t> LimitTick(const GameRules& rules, const MatchInfo& info, std::uint64_t stepNanoseconds);

struct JudgeRoundsSystem final {
    static constexpr std::string_view kName = "JudgeRounds";
};

// Registers RoundOver, ExtractPoint (world/Fixtures.hpp: its scene kind only reads it) and JudgeRounds.
void RegisterRoundEnd(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
