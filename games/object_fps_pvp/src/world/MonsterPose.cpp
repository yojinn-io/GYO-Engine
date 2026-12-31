#include "object_fps_pvp/world/MonsterPose.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace object_fps_pvp::world {

namespace {

constexpr float kWholeRound = static_cast<float>(std::numeric_limits<std::uint16_t>::max()) + 1.0F;
// Of walking, and of running.
constexpr float kAllOfIt = static_cast<float>(std::numeric_limits<std::uint8_t>::max());

// The step of 0 for what has not been yet.
std::optional<std::uint64_t> StepOf(const std::uint64_t tick) { return tick == 0 ? std::nullopt : std::optional(tick); }

} // namespace

void StepGait(const character::MonsterModel& model, const float metres, const double seconds, MonsterGait& gait) {
    if (!model.walk) return;
    // Slower it stands: what a wall or another body leaves of a step is no walk.
    constexpr double kStandsUnder = 0.05;
    const bool walks = metres > kStandsUnder * seconds;
    // (One at least, however long the fade is.)
    const int by = std::max(1, static_cast<int>(std::lround(std::min(seconds / model.fadeSeconds, 1.0) * kAllOfIt)));
    const auto toward = [by](const std::uint8_t from, const int to) { return static_cast<std::uint8_t>(std::clamp(to, from - by, from + by)); };
    gait.walking = toward(gait.walking, walks ? static_cast<int>(kAllOfIt) : 0);
    if (model.run && walks) {
        const float slow = character::FeetSpeed(model, *model.walk, *model.stride), fast = character::FeetSpeed(model, model.run->clip, model.run->stride);
        const float much = std::clamp((metres / static_cast<float>(seconds) - slow) / (fast - slow), 0.0F, 1.0F);
        gait.running = toward(gait.running, static_cast<int>(std::lround(much * kAllOfIt)));
    }
    const double round = model.clips[*model.walk].duration;
    double goes = 0.0;
    if (model.stride) goes = metres / (model.run ? std::lerp(*model.stride, model.run->stride, static_cast<float>(gait.running) / kAllOfIt) : *model.stride);
    else if (gait.walking != 0 && round > 0.0) goes = seconds / round;
    gait.round = static_cast<std::uint16_t>(gait.round + std::lround(std::fmod(goes, 1.0) * kWholeRound));
}

MonsterGait BlendGaits(const MonsterGait& a, const MonsterGait& b, const float fraction) {
    const auto ahead = static_cast<std::uint16_t>(b.round - a.round);
    const auto between = [fraction](const std::uint8_t from, const std::uint8_t to) {
        return static_cast<std::uint8_t>(from + std::lround(static_cast<float>(static_cast<int>(to) - static_cast<int>(from)) * fraction));
    };
    return {static_cast<std::uint16_t>(a.round + std::lround(static_cast<float>(ahead) * fraction)), between(a.walking, b.walking), between(a.running, b.running)};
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
                                 .round = static_cast<float>(seen.body.gait.round) / kWholeRound, .walking = static_cast<float>(seen.body.gait.walking) / kAllOfIt,
                                 .running = static_cast<float>(seen.body.gait.running) / kAllOfIt,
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
