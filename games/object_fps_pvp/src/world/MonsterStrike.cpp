#include "object_fps_pvp/world/MonsterStrike.hpp"

#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/RoundReport.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "world/Hurting.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/net/Replication.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <optional>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace N = GYO::Engine::Net;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const MonsterAct& v) {
    HashValue(h, v.attack);
    HashValue(h, v.since);
}

AttackPhase PhaseOf(const character::CharacterDefinition& kind, const MonsterAct& act, const std::uint64_t tick, const std::uint64_t stepNanoseconds) {
    if (act.since == 0 || tick < act.since || act.attack >= kind.attacks.size()) return AttackPhase::None;
    const sim::AttackSteps steps = sim::StepsOf(kind.attacks[act.attack], stepNanoseconds);
    const std::uint64_t passed = tick - act.since;
    if (passed < steps.strike) return AttackPhase::Windup;
    if (passed == steps.strike) return AttackPhase::Strike;
    return passed < steps.over ? AttackPhase::Recovery : AttackPhase::None;
}

sim::UprightBody UprightOf(const character::CharacterDefinition& kind, const MonsterBody& body) {
    return {body.feet, sim::BodyHeight(kind.bodySize, false), kind.bodySize.radius};
}
sim::UprightBody UprightOf(const character::CharacterDefinition& kind, const PlayerBody& body) {
    return {body.feet, sim::BodyHeight(kind.bodySize, body.crouched != 0), kind.bodySize.radius};
}

namespace {

N::Codec<MonsterAct> MonsterActCodec() {
    return {[](N::NetWriter& w, const MonsterAct& v) {
                w.Value(v.attack);
                w.Value(v.since);
            },
            [](N::NetReader& r, MonsterAct& v) { return r.Value(v.attack) && r.Value(v.since); }, 1};
}

using Strikers = K::Query<K::Read<MonsterAct>, K::Read<MonsterBody>, K::Read<MonsterHealth>, K::Read<CharacterKindId>>;
// (A player SeatPlayers has not seated, without a PlayerMotion, is not in the match.)
using Struck = K::Query<K::Read<PlayerBody>, K::Read<CharacterKindId>, K::Write<PlayerCombat>, K::Write<HitLog>, K::With<PlayerMotion>>;

// Each monster whose attack strikes in this step, by ascending id: every living player it reaches with no wall between its
// eyes and the middle of the player's body takes the damage, on the first part of its kind (an animation of a hit needs
// one). Whether one player may hurt another does not matter here, only whether the stage hurts the players.
K::SystemResult StrikePlayers(Strikers strikers, Struck players, Harm harm, Walls walls, K::Res<GameRules> rules, K::Res<MatchInfo> info,
                              K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const auto nanos = static_cast<std::uint64_t>(time->delta);
    if (nanos == 0 || !IsPlaying(*info, now) || !rules->tables.harm.playersTakeDamage) return {};
    const StatView view = ViewOf(*rules, harm.weapons.items);
    constexpr sim::HitPart kFirstPart{1};
    for (const K::EntityId striker : strikers.Entities()) {
        const character::CharacterDefinition& kind = KindOf(*rules, *strikers.Get<CharacterKindId>(striker));
        const MonsterAct& act = *strikers.Get<MonsterAct>(striker);
        if (!strikers.Get<MonsterHealth>(striker)->Alive() || PhaseOf(kind, act, now, nanos) != AttackPhase::Strike) continue;
        const sim::MeleeAttack& attack = kind.attacks[act.attack];
        const MonsterBody& body = *strikers.Get<MonsterBody>(striker);
        const sim::UprightBody from = UprightOf(kind, body);
        const Math::Vec3 eye = body.feet + Math::Vec3{0.0F, kind.bodySize.eyeHeight, 0.0F};
        for (const K::EntityId player : players.Entities()) {
            if (players.Get<PlayerCombat>(player)->life != sim::LifeState::Alive) continue;
            const CharacterKindId struckKind = *players.Get<CharacterKindId>(player);
            const sim::UprightBody to = UprightOf(KindOf(*rules, struckKind), *players.Get<PlayerBody>(player));
            if (!sim::Reaches(attack, from, body.yaw, to)) continue;
            auto clear = ClearBetween(walls, eye, to.feet + Math::Vec3{0.0F, 0.5F * to.height, 0.0F});
            if (!clear) return PhysicsFailed(clear.error());
            if (!*clear) continue;
            const std::optional<sim::BodyPart> part = FinalBodyPart(view, player, struckKind, kFirstPart);
            GYO_ASSERT(part && "a kind has a part, one at least (sim::ParseHealth)");
            TakeHit(harm, *rules, {player, players.GetMut<PlayerCombat>(player), players.GetMut<HitLog>(player)}, Hit{now, striker, kFirstPart}, *part,
                    sim::AttackDamage(attack, *part), nanos);
        }
    }
    return {};
}

} // namespace

void RegisterMonsterStrikes(O::WorldSetup& setup) {
    const bool networked = Networked(setup);
    A::AuthorityEntry(setup).Component<MonsterAct>("MonsterAct", {.rollback = A::RollbackChoice::NoRollback});
    if (networked) N::NetEntry(setup).Replicate<MonsterAct>("MonsterAct", MonsterActCodec());
    K::SystemOptions strike = FixedSystem(std::string(StrikePlayersSystem::kName), std::string(O::DefaultSchedules::postUpdate), {JudgeShotsSystem{}}, networked);
    // Before all that goes by who died in this step: its corpse, its round, its next life.
    strike.mounts.front().before = {TallyRoundsSystem{}, RespawnPlayersSystem{}, ItemMoveSet{}};
    // It writes decision data that does not roll back (as JudgeShots).
    RB::RollbackEntry(setup).SkipDuringResimulation(strike);
    setup.Registrar().AddSystem<&StrikePlayers>(std::move(strike));
}

} // namespace object_fps_pvp::world
