#pragma once

// What a brain's own file says of how long it does things, for the tests of the shipped ones.

#include "MonsterTestSupport.hpp"

#include "object_fps_pvp/sim/Brain.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

namespace object_fps_pvp::test {

// How much later than its time is over it may turn to something else: at its next thought.
inline std::uint64_t ThoughtOf(const sim::Brain& brain) { return Ticks(brain.thinkSeconds) + 1; }
// What a brain says of how long: the seconds are its author's, so no test here says them again. One number only: where a
// state asks it twice, both times the same.
inline double Asks(const sim::Brain& brain, const std::string& state, const sim::BrainConditionKind kind, const bool most = false) {
    const auto from = std::ranges::find(brain.states, state, &sim::BrainState::name);
    REQUIRE_MESSAGE(from != brain.states.end(), brain.id << " has no state " << state);
    const sim::BrainCondition* asked = nullptr;
    for (const sim::BrainTransition& to : from->to) {
        for (const sim::BrainCondition& when : to.when) {
            if (when.is != kind) continue;
            REQUIRE_MESSAGE((asked == nullptr || *asked == when), brain.id << "'s " << state << " asks it twice, and not the same");
            asked = &when;
        }
    }
    REQUIRE_MESSAGE(asked != nullptr, brain.id << "'s " << state << " does not ask it");
    return most ? std::max(asked->value, asked->upTo) : asked->value;
}
// How many steps it stays in a state it leaves after a time.
struct Stay final {
    std::uint64_t least = 0;
    std::uint64_t most = 0;
};
inline Stay StayIn(const sim::Brain& brain, const std::string& state) {
    const auto kind = sim::BrainConditionKind::InState;
    return {Ticks(Asks(brain, state, kind)), Ticks(Asks(brain, state, kind, true)) + ThoughtOf(brain)};
}
// How long after it last saw him it is no longer after him.
inline double GivesUp(const sim::Brain& brain) { return std::max(brain.sight.loseSeconds, Asks(brain, "hunt", sim::BrainConditionKind::TargetUnseen)); }

} // namespace object_fps_pvp::test
