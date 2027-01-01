#pragma once

// What a brain's own file says of how long it does things, for the tests of the shipped ones.

#include "MonsterTestSupport.hpp"

#include "object_fps_pvp/sim/Brain.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

namespace object_fps_pvp::test {

// How much later than its time is over it may turn to something else: at its next thought.
inline const std::uint64_t kThought = Ticks(0.1) + 1;
// What a brain says of how long: the seconds are its author's, so no test here says them again.
inline double Asks(const sim::Brain& brain, const std::string& state, const sim::BrainConditionKind kind, const bool most = false) {
    const auto from = std::ranges::find(brain.states, state, &sim::BrainState::name);
    REQUIRE_MESSAGE(from != brain.states.end(), "[mb-melee-read] no state " << state);
    for (const sim::BrainTransition& to : from->to) {
        const auto asked = std::ranges::find(to.when, kind, &sim::BrainCondition::is);
        if (asked != to.when.end()) return most ? std::max(asked->value, asked->upTo) : asked->value;
    }
    FAIL("[mb-melee-read] " << state << " does not ask it");
    return 0.0;
}
// How many steps it stays in a state it leaves after a time.
struct Stay final {
    std::uint64_t least = 0;
    std::uint64_t most = 0;
};
inline Stay StayIn(const sim::Brain& brain, const std::string& state) {
    const auto kind = sim::BrainConditionKind::InState;
    return {Ticks(Asks(brain, state, kind)), Ticks(Asks(brain, state, kind, true)) + kThought};
}
// How long after it last saw him it is no longer after him.
inline double GivesUp(const sim::Brain& brain) { return std::max(brain.sight.loseSeconds, Asks(brain, "hunt", sim::BrainConditionKind::TargetUnseen)); }

} // namespace object_fps_pvp::test
