#include "object_fps_pvp/world/MonsterPose.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace object_fps_pvp::world {

namespace {

constexpr float kWholeRound = static_cast<float>(std::numeric_limits<std::uint16_t>::max()) + 1.0F;
constexpr float kAllWalk = static_cast<float>(std::numeric_limits<std::uint8_t>::max());

// The step of 0 for what has not been yet.
std::optional<std::uint64_t> StepOf(const std::uint64_t tick) { return tick == 0 ? std::nullopt : std::optional(tick); }

} // namespace

void StepGait(const character::MonsterModel& model, const float metres, const double seconds, MonsterGait& gait) {
    if (!model.walk) return;
    // Slower it stands: what a wall or another body leaves of a step is no walk.
    constexpr double kStandsUnder = 0.05;
    const bool walks = metres > kStandsUnder * seconds;
    // (One at least, however long the fade is.)
    const int by = std::max(1, static_cast<int>(std::lround(std::min(seconds / model.fadeSeconds, 1.0) * kAllWalk)));
    gait.walking = static_cast<std::uint8_t>(std::clamp(gait.walking + (walks ? by : -by), 0, static_cast<int>(kAllWalk)));
    const double round = model.clips[*model.walk].duration;
    double goes = 0.0;
    if (model.stride) goes = metres / *model.stride;
    else if (gait.walking != 0 && round > 0.0) goes = seconds / round;
    gait.round = static_cast<std::uint16_t>(gait.round + std::lround(std::fmod(goes, 1.0) * kWholeRound));
}

MonsterGait BlendGaits(const MonsterGait& a, const MonsterGait& b, const float fraction) {
    const auto ahead = static_cast<std::uint16_t>(b.round - a.round);
    const int more = static_cast<int>(b.walking) - static_cast<int>(a.walking);
    return {static_cast<std::uint16_t>(a.round + std::lround(static_cast<float>(ahead) * fraction)),
            static_cast<std::uint8_t>(a.walking + std::lround(static_cast<float>(more) * fraction))};
}

bool Flinches(const character::CharacterDefinition& kind, const MonsterAct& act, const MonsterHealth& health, const std::uint64_t tick,
              const std::uint64_t stepNanoseconds) {
    if (!kind.monster || !kind.monster->model->hurt || PhaseOf(kind, act, tick, stepNanoseconds) != AttackPhase::None) return false;
    const character::MonsterModel& model = *kind.monster->model;
    return health.hurtTick == 0 || tick >= health.hurtTick + sim::TicksFor(model.clips[*model.hurt].duration, stepNanoseconds);
}

bool ActsInOwnStep(const character::CharacterDefinition& kind, const MonsterAct& act) {
    return act.attack < kind.attacks.size() && kind.attacks[act.attack].landings > 0;
}

character::PoseMoment PoseMomentOf(const character::CharacterDefinition& kind, const SeenMonster& seen) {
    character::PoseMoment moment{.step = seen.time, .stepNanoseconds = seen.now.stepNanoseconds, .number = seen.id,
                                 .round = static_cast<float>(seen.body.gait.round) / kWholeRound, .walking = static_cast<float>(seen.body.gait.walking) / kAllWalk,
                                 .hurt = StepOf(seen.hurtTick), .died = StepOf(seen.deathTick)};
    const bool own = ActsInOwnStep(kind, seen.now.act);
    const MonsterAct& act = own ? seen.now.act : seen.act;
    if (act.since == 0) return moment;
    // One that is seen in the own step is over there once another has begun: it is not played again in the body's time.
    if (!own && ActsInOwnStep(kind, act)) return moment;
    moment.act = character::PoseMoment::Act{act.attack, act.since};
    if (own) moment.act->step = static_cast<double>(seen.now.stopped ? std::min(seen.now.tick, *seen.now.stopped) : seen.now.tick);
    return moment;
}

std::vector<character::HitShape> StruckShapes(const character::CharacterDefinition& kind, const SeenMonster& seen, character::MonsterPoser& poser) {
    if (kind.monster) return character::PlaceStruck(kind, PoseMomentOf(kind, seen), seen.body.feet, seen.body.yaw, poser);
    std::vector<character::HitShape> shapes;
    for (const PlacedPart& part : PlaceParts(kind, seen.body.feet, seen.body.yaw, seen.now)) {
        if (!part.covered) shapes.push_back(part.shape);
    }
    return shapes;
}

} // namespace object_fps_pvp::world
