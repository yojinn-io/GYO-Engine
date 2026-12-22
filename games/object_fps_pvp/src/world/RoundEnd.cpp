#include "object_fps_pvp/world/RoundEnd.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <set>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const RoundOver& v) {
    HashValue(h, static_cast<std::uint8_t>(v.result));
    HashValue(h, v.tick);
}

std::optional<std::uint64_t> LimitTick(const GameRules& rules, const MatchInfo& info, const std::uint64_t stepNanoseconds) {
    const std::optional<double>& seconds = rules.tables.timeLimit.seconds;
    if (!seconds || info.phase != MatchPhase::Playing || stepNanoseconds == 0) return std::nullopt;
    return info.startTick + sim::TicksFor(*seconds, stepNanoseconds);
}

namespace {

// A dead player's round is over once the death rules' time has passed, where they end it (PlayerCombat::respawnTick: the
// step its death's wait is over, whichever way follows).
bool DeathEndsRound(const sim::DeathRules& death, const PlayerCombat& combat, const std::uint64_t now) {
    return death.after == sim::AfterDeath::End && combat.life == sim::LifeState::Dead && now >= combat.respawnTick;
}

K::SystemResult JudgeRounds(K::MessageReader<Interacted> interacted, K::Query<K::Read<ExtractPoint>> points,
                            K::Query<K::Read<Owner>, K::Read<PlayerCombat>> players, K::Query<K::Read<RoundOver>> over,
                            K::Query<K::Read<DepartureRecord>> departed,
                            K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time,
                            K::CommandsFor<K::Inserts<RoundOver>, K::Removes<>> commands) {
    const std::uint64_t now = tick->value;
    // The players out in this step (the commands apply after the System).
    std::set<K::EntityId> out;
    for (const Interacted* used : interacted.Read()) {
        if (!points.Contains(used->target) || !players.Contains(used->actor) || over.Contains(used->actor)) continue;
        if (out.insert(used->actor).second) commands.Insert(used->actor, RoundOver{RoundResult::Extracted, now});
    }
    const std::optional<std::uint64_t> limit = LimitTick(*rules, *info, static_cast<std::uint64_t>(time->delta));
    const bool late = limit && now >= *limit;
    players.ForEach([&](const K::EntityId id, const Owner&, const PlayerCombat& combat) {
        if (over.Contains(id) || out.contains(id)) return;
        // One that has set off at a gate is on its way: how fast what comes next loads does not make it late.
        if ((late && !departed.Contains(id)) || DeathEndsRound(rules->tables.death, combat, now)) commands.Insert(id, RoundOver{RoundResult::Failed, now});
    });
    return {};
}

} // namespace

void RegisterRoundEnd(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<ExtractPoint>({.name = "ExtractPoint"});
    A::AuthorityEntry(setup).Component<RoundOver>("RoundOver", {.rollback = A::RollbackChoice::NoRollback});
    // Decision data that does not roll back, as CountDepartures writes: never resimulated.
    K::SystemOptions judge = FixedSystem(std::string(JudgeRoundsSystem::kName), std::string(O::DefaultSchedules::postUpdate),
                                         {JudgeInteractionsSystem{}}, Networked(setup));
    RB::RollbackEntry(setup).SkipDuringResimulation(judge);
    r.AddSystem<&JudgeRounds>(std::move(judge));
}

} // namespace object_fps_pvp::world
