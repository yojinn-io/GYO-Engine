#pragma once

// What a monster on a model is posed by (pvp-monster-model declaration 3.3, 4.2): how its legs go, its last hurt, and the
// moment of its pose for who sees it at a time. The Match judges a shot by these and a Client draws by them: both call the
// same, so that what is shot at is where it is seen.

#include "object_fps_pvp/character/MonsterModel.hpp"
#include "object_fps_pvp/world/MonsterParts.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/Monsters.hpp"

#include <cstdint>
#include <vector>

namespace object_fps_pvp::world {

// The gait of a living one a step on, in which it went so far over the ground. On feet the walk goes by what goes by under
// them (MonsterModel::stride); without, at its own speed for as long as it shows. Walking and standing pass into each other
// in the model's fade_seconds. A model without a walk has none. With a run, one that goes as fast as the feet of the walk
// walks, as fast as those of the run or faster runs, and between them is as far in between; it comes there in fade_seconds
// too. What stands keeps how much it ran, for it stops out of that.
void StepGait(const character::MonsterModel& model, float metres, double seconds, MonsterGait& gait);
// Between two of one monster, the first one's fraction of the way to the later: the round goes on, from its end over its
// beginning too.
[[nodiscard]] MonsterGait BlendGaits(const MonsterGait& a, const MonsterGait& b, float fraction);

// Whether a shot that takes some of its health now is shown on it (MonsterHealth::hurtTick): its model has a clip for it,
// the last one is over, and it does not attack.
[[nodiscard]] bool Flinches(const character::CharacterDefinition& kind, const MonsterAct& act, const MonsterHealth& health, std::uint64_t tick,
                            std::uint64_t stepNanoseconds);
// Its last hurt at a time between two states of it: the later state's, unless that came after the time. (The Match keeps
// the bodies of a step before it judges the step's shots, so the hurt of a step is in the next.)
[[nodiscard]] constexpr std::uint64_t HurtAt(const std::uint64_t a, const std::uint64_t b, const double time) noexcept {
    return static_cast<double>(b) <= time ? b : a;
}

// Whether what it does is seen as of the step of who sees it, not of the time its body is seen at: an attack with landings
// is told on the ground, and strikes there in that step (pvp-boss declaration 6.1).
[[nodiscard]] bool ActsInOwnStep(const character::CharacterDefinition& kind, const MonsterAct& act);

// A monster as somebody sees it.
struct SeenMonster final {
    K::EntityId id = 0;
    // The time it is seen at, in steps with their fraction, and what it was then.
    double time = 0.0;
    MonsterBody body{};
    MonsterAct act{};
    std::uint64_t hurtTick = 0;
    std::uint64_t deathTick = 0;
    // What it does in the own step of who sees it.
    ActMoment now{};
};
[[nodiscard]] character::PoseMoment PoseMomentOf(const character::CharacterDefinition& kind, const SeenMonster& seen);
// The shapes a shot meets on it, where it is seen: its model's in its pose, or its blocks but the covered ones.
[[nodiscard]] std::vector<character::HitShape> StruckShapes(const character::CharacterDefinition& kind, const SeenMonster& seen,
                                                            character::MonsterPoser& poser);

} // namespace object_fps_pvp::world
