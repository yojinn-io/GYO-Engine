#pragma once

// What a player's round came to, for the page shown after it (pvp-result-page declaration 2.1): how it ended, how long
// it was played, whom it killed and, when it failed, what was lost with it. The authority counts it, as a Client sees
// only the latest states and may miss what lies between two of them:
//
//   FixedUpdate/PostUpdate TallyRounds  after JudgeShots and StrikePlayers: each death of this step to its killer's RoundTally, and what
//                                       the dead carried to its own, before the death rules move the items
//
// No rule reads any of it, and nothing of it is replicated: the Match sends the report once, with the settlement
// (CarriedOut), and a Local World's Client reads it where it plays.

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// How a round ended, in more words than what it settles to (RoundResult): GaveUp is a single player's way out of the
// game, which no World judges.
enum class RoundCause : std::uint8_t { Extracted = 0, Died = 1, TimeUp = 2, GaveUp = 3 };

// What the authority counts of a player's round while it goes on. Not decision data.
struct RoundTally final {
    static constexpr bool kInSummary = false;
    std::uint32_t playersKilled = 0;
    // What the player carried when it died last: by the time its round is settled the items may be on its corpse, or on
    // whoever searched it.
    std::vector<CarriedItem> carriedAtDeath;
};

struct RoundReport final {
    RoundCause cause = RoundCause::Extracted;
    // From the start of the match on the leg to the end of the round; a death's wait is not played.
    std::uint32_t seconds = 0;
    std::uint32_t playersKilled = 0;
    // What the player had when the round failed (one that extracted lost nothing).
    std::vector<CarriedItem> lost;
    friend bool operator==(const RoundReport&, const RoundReport&) = default;
};

// The report of a round that ends with this result at the step now (over: what JudgeRounds wrote, none when something
// else ends it). carried: what the player holds now.
[[nodiscard]] RoundReport ReportRound(RoundResult result, const RoundOver* over, const PlayerCombat& combat, const RoundTally& tally,
                                      std::vector<CarriedItem> carried, const MatchInfo& info, std::uint64_t now, std::uint64_t stepNanoseconds);

struct TallyRoundsSystem final {
    static constexpr std::string_view kName = "TallyRounds";
};

// Registers RoundTally and TallyRounds.
void RegisterRoundReport(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
