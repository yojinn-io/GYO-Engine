#include "object_fps_pvp/world/MonsterStrike.hpp"

#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/RoundReport.hpp"
#include "world/Hurting.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/net/Replication.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const MonsterAct& v) {
    HashValue(h, v.attack);
    HashValue(h, v.since);
    HashValue(h, v.landings);
    for (const Math::Vec3& at : v.Landings()) {
        for (const float value : {at.x, at.y, at.z}) HashValue(h, value);
    }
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

Math::Vec3 MiddleOf(const sim::UprightBody& body) { return body.feet + Math::Vec3{0.0F, 0.5F * body.height, 0.0F}; }

// Whether no wall takes a monster's blow at a body: none between its eyes and the middle of the body. (A player crouched or
// not, whose eyes it sees over a low wall, may be behind it all the same.)
Base::Result<bool, P::Physics3dError> Open(const Walls& walls, const character::CharacterDefinition& kind, const MonsterBody& body,
                                           const sim::UprightBody& target) {
    return ClearBetween(walls, body.feet + Math::Vec3{0.0F, kind.bodySize.eyeHeight, 0.0F}, MiddleOf(target));
}

// Those an attack with landings may be aimed at now: its target, or all it sees. (A circle comes down from over the ground
// it is told on: to see whom it goes to is enough. A box goes out from the body, as an arc.)
Base::Result<std::vector<Prey>, P::Physics3dError> AimableAt(const Walls& walls, const Attacker& attacker, const sim::MeleeAttack& attack,
                                                             const Quarry& quarry) {
    std::vector<Prey> aimable;
    if (attack.aim == sim::AttackAim::Turns) {
        aimable = quarry.seen;
    } else if (quarry.target) {
        aimable.push_back(*quarry.target);
    }
    std::erase_if(aimable, [&](const Prey& prey) { return !sim::MayLandAt(attack, UprightOf(attacker.kind, attacker.body), prey.body); });
    if (attack.shape != sim::AttackShape::Box) return aimable;
    std::vector<Prey> open;
    for (const Prey& prey : aimable) {
        auto clear = Open(walls, attacker.kind, attacker.body, prey.body);
        if (!clear) return Base::Err(std::move(clear).error());
        if (*clear) open.push_back(prey);
    }
    return open;
}

} // namespace

Base::Result<std::vector<std::string_view>, P::Physics3dError> ReadyAttacks(const Walls& walls, const Attacker& attacker,
                                                                            const std::vector<std::uint64_t>& ready, const Quarry& quarry,
                                                                            const std::uint64_t now) {
    const character::CharacterDefinition& kind = attacker.kind;
    GYO_ASSERT(ready.size() == kind.attacks.size() && "a monster is spawned with a tick for each of its kind's attacks");
    std::vector<std::string_view> names;
    // Whether no wall is before the target: asked once, by the first arc that goes to it.
    std::optional<bool> targetOpen;
    for (std::size_t i = 0; i < kind.attacks.size(); ++i) {
        const sim::MeleeAttack& attack = kind.attacks[i];
        if (now < ready[i]) continue;
        if (attack.shape != sim::AttackShape::Arc) {
            auto aimable = AimableAt(walls, attacker, attack, quarry);
            if (!aimable) return Base::Err(std::move(aimable).error());
            if (!aimable->empty()) names.push_back(attack.name);
            continue;
        }
        if (!quarry.target || !sim::Aimed(attack, UprightOf(kind, attacker.body), attacker.body.yaw, quarry.target->body)) continue;
        if (!targetOpen) {
            auto open = Open(walls, kind, attacker.body, quarry.target->body);
            if (!open) return Base::Err(std::move(open).error());
            targetOpen = *open;
        }
        if (*targetOpen) names.push_back(attack.name);
    }
    return names;
}

Base::Result<void, P::Physics3dError> BeginAttack(const Walls& walls, const GameRules& rules, const Attacker& attacker, const std::string_view name,
                                                  const Quarry& quarry, const std::uint64_t now, const std::uint64_t stepNanoseconds,
                                                  const AttackMemory& memory, K::Mut<MonsterAct>& act) {
    const std::vector<sim::MeleeAttack>& attacks = attacker.kind.attacks;
    const auto found = std::find_if(attacks.begin(), attacks.end(), [&](const sim::MeleeAttack& one) { return one.name == name; });
    GYO_ASSERT(found != attacks.end() && "a spawn's character has every attack its brain names (ParseMonsterSpawn)");
    const auto index = static_cast<std::size_t>(found - attacks.begin());
    if (now < memory.ready[index]) return {};
    MonsterAct begun{.attack = static_cast<std::uint8_t>(index), .since = now};
    if (found->shape != sim::AttackShape::Arc) {
        auto aimable = AimableAt(walls, attacker, *found, quarry);
        if (!aimable) return Base::Err(std::move(aimable).error());
        if (aimable->empty()) return {};
        // By ascending id from the one after whom the last went to, and round: who left is passed over.
        const auto next = std::find_if(aimable->begin(), aimable->end(), [&](const Prey& prey) { return prey.id > memory.lastAimed; });
        std::rotate(aimable->begin(), next, aimable->end());
        for (const Prey& prey : *aimable) {
            if (begun.landings == found->landings) break;
            auto ground = GroundUnder(walls, rules, prey.body.feet, prey.body.radius);
            if (!ground) return Base::Err(std::move(ground).error());
            begun.at[begun.landings++] = sim::LandingFor(*found, UprightOf(attacker.kind, attacker.body), attacker.body.yaw, *ground);
            if (found->aim == sim::AttackAim::Turns) memory.lastAimed = prey.id;
        }
    }
    *act = begun;
    memory.ready[index] = now + sim::StepsOf(*found, stepNanoseconds).ready;
    return {};
}

namespace {

N::Codec<MonsterAct> MonsterActCodec() {
    return {[](N::NetWriter& w, const MonsterAct& v) {
                w.Value(v.attack);
                w.Value(v.since);
                w.Value(v.landings);
                for (const Math::Vec3& at : v.Landings()) {
                    for (const float value : {at.x, at.y, at.z}) w.Value(value);
                }
            },
            [](N::NetReader& r, MonsterAct& v) {
                if (!r.Value(v.attack) || !r.Value(v.since) || !r.Value(v.landings) || v.landings > v.at.size()) return false;
                for (std::size_t i = 0; i < v.landings; ++i) {
                    if (!r.Value(v.at[i].x) || !r.Value(v.at[i].y) || !r.Value(v.at[i].z)) return false;
                }
                return true;
            },
            2};
}

using Strikers = K::Query<K::Read<MonsterAct>, K::Read<MonsterBody>, K::Read<MonsterHealth>, K::Read<CharacterKindId>>;
// (A player SeatPlayers has not seated, without a PlayerMotion, is not in the match.)
using Struck = K::Query<K::Read<PlayerBody>, K::Read<CharacterKindId>, K::Write<PlayerCombat>, K::Write<HitLog>, K::With<PlayerMotion>>;

// Whether an attack that strikes now meets a body, and no wall takes it: an arc's and a box's goes out from the
// monster's eyes, a circle's comes from over its landing.
Base::Result<bool, P::Physics3dError> Meets(const Walls& walls, const Attacker& attacker, const sim::MeleeAttack& attack, const MonsterAct& act,
                                            const sim::UprightBody& struck) {
    const sim::UprightBody from = UprightOf(attacker.kind, attacker.body);
    if (attack.shape == sim::AttackShape::Arc) {
        if (!sim::Reaches(attack, from, attacker.body.yaw, struck)) return false;
        return Open(walls, attacker.kind, attacker.body, struck);
    }
    for (const Math::Vec3& landing : act.Landings()) {
        if (!sim::Covers(attack, from, landing, struck)) continue;
        auto open = attack.shape == sim::AttackShape::Box
                        ? Open(walls, attacker.kind, attacker.body, struck)
                        : ClearBetween(walls, landing + Math::Vec3{0.0F, 0.5F * attack.heightMetres, 0.0F}, MiddleOf(struck));
        if (!open || *open) return open;
    }
    return false;
}

// Each monster whose attack strikes in this step, by ascending id: every living player it reaches and no wall is
// before (Meets) takes the damage, once, on the first part of its kind (an animation of a hit needs
// one). Whether one player may hurt another does not matter here, only whether the stage hurts the players.
K::SystemResult StrikePlayers(Strikers strikers, Struck players, Harm harm, Walls walls, K::Res<GameRules> rules, K::Res<WT::Tick> tick,
                              K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const auto nanos = static_cast<std::uint64_t>(time->delta);
    if (nanos == 0 || !rules->tables.harm.playersTakeDamage) return {};
    const StatView view = ViewOf(*rules, harm.weapons.items);
    constexpr sim::HitPart kFirstPart{1};
    for (const K::EntityId striker : strikers.Entities()) {
        const character::CharacterDefinition& kind = KindOf(*rules, *strikers.Get<CharacterKindId>(striker));
        const MonsterAct& act = *strikers.Get<MonsterAct>(striker);
        if (!strikers.Get<MonsterHealth>(striker)->Alive() || PhaseOf(kind, act, now, nanos) != AttackPhase::Strike) continue;
        const sim::MeleeAttack& attack = kind.attacks[act.attack];
        const MonsterBody& body = *strikers.Get<MonsterBody>(striker);
        for (const K::EntityId player : players.Entities()) {
            if (players.Get<PlayerCombat>(player)->life != sim::LifeState::Alive) continue;
            const CharacterKindId struckKind = *players.Get<CharacterKindId>(player);
            const sim::UprightBody to = UprightOf(KindOf(*rules, struckKind), *players.Get<PlayerBody>(player));
            const auto met = Meets(walls, {kind, body}, attack, act, to);
            if (!met) return PhysicsFailed(met.error());
            if (!*met) continue;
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
