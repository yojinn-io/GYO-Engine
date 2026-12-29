#include "object_fps_pvp/world/RoundReport.hpp"

#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "world/ItemStates.hpp"
#include "world/Wielding.hpp"

#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace WT = GYO::Engine::WorldTime;

RoundReport ReportRound(const RoundResult result, const RoundOver* over, const PlayerCombat& combat, const RoundTally& tally,
                        std::vector<CarriedItem> carried, const MatchInfo& info, const std::uint64_t now, const std::uint64_t stepNanoseconds) {
    RoundReport report;
    report.playersKilled = tally.playersKilled;
    std::uint64_t end = over != nullptr ? over->tick : now;
    if (result == RoundResult::Failed) {
        // Dead is dead, though the time limit came during its wait: the player saw itself die. A death in a step after
        // the round was over (a frame may run several) is none of the round's.
        const bool dead = combat.life == sim::LifeState::Dead && combat.lifeTick <= end;
        report.cause = dead ? RoundCause::Died : RoundCause::TimeUp;
        report.lost = dead ? tally.carriedAtDeath : std::move(carried);
        if (dead) end = combat.lifeTick;
    }
    if (info.phase == MatchPhase::Playing && end > info.startTick) {
        report.seconds = static_cast<std::uint32_t>((end - info.startTick) * stepNanoseconds / 1'000'000'000U);
    }
    return report;
}

namespace {

// By state, as LeaveCorpses: dead since this tick, so each death is counted in the one step it happens. The killer is
// who struck last in that very step: a body that fell to its death was struck by nobody then.
K::SystemResult TallyRounds(K::Query<K::Read<PlayerCombat>, K::Read<HitLog>> players, K::Query<K::Write<RoundTally>> tallies, HeldQuery held,
                            ItemQuery items, K::Query<K::Read<Magazine>> magazines, K::Query<K::Read<Stack>> stacks, K::Res<GameRules> rules,
                            K::Res<WT::Tick> tick) {
    const ItemStates states{magazines, stacks};
    players.ForEach([&](const K::EntityId id, const PlayerCombat& combat, const HitLog& hits) {
        if (combat.life != sim::LifeState::Dead || combat.lifeTick != tick->value) return;
        if (auto own = tallies.GetMut<RoundTally>(id)) own->carriedAtDeath = CarriedOf(*rules, held, items, states, id);
        const Hit* last = hits.Last();
        if (last == nullptr || last->tick != combat.lifeTick) return;
        if (auto killer = tallies.GetMut<RoundTally>(last->attacker)) ++killer->playersKilled;
    });
    return {};
}

} // namespace

void RegisterRoundReport(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<RoundTally>({.name = "RoundTally"});
    // Before the dead's items go to a corpse. A step run again would count its deaths again.
    K::SystemOptions tally = FixedSystem(std::string(TallyRoundsSystem::kName), std::string(O::DefaultSchedules::postUpdate), {JudgeShotsSystem{}},
                                         Networked(setup));
    tally.mounts.front().before = {ItemMoveSet{}};
    GYO::Engine::Rollback::RollbackEntry(setup).SkipDuringResimulation(tally);
    r.AddSystem<&TallyRounds>(std::move(tally));
}

} // namespace object_fps_pvp::world
