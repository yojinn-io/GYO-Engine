#include "object_fps_pvp/world/MonsterMind.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"
#include "object_fps_pvp/sim/Movement.hpp"
#include "object_fps_pvp/sim/PlanarMovement.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "object_fps_pvp/world/WalkBody.hpp"
#include "world/Overloaded.hpp"
#include "world/Wielding.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Result.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

namespace {

void HashPlace(K::Hasher& h, const Math::Vec3& v) {
    for (const float value : {v.x, v.y, v.z}) HashValue(h, value);
}
void HashFlag(K::Hasher& h, const bool v) { HashValue(h, static_cast<std::uint8_t>(v ? 1 : 0)); }

} // namespace

void HashValue(K::Hasher& h, const MonsterBrain& v) {
    HashValue(h, v.brain);
    HashPlace(h, v.home);
    HashValue(h, v.homeYaw);
    HashFlag(h, v.standing.has_value());
    if (v.standing) {
        HashValue(h, v.standing->state);
        for (const std::uint64_t tick : v.standing->entered) HashValue(h, tick);
        HashFlag(h, v.standing->doing.has_value());
        HashValue(h, v.standing->doing.value_or(0));
    }
    HashValue(h, v.target);
    HashFlag(h, v.seesTarget);
    HashValue(h, v.seenTick);
    HashFlag(h, v.lastKnown.has_value());
    if (v.lastKnown) HashPlace(h, *v.lastKnown);
    HashFlag(h, v.heard);
    HashFlag(h, v.hurt);
    HashValue(h, static_cast<std::uint64_t>(v.attackReady.size()));
    for (const std::uint64_t ready : v.attackReady) HashValue(h, ready);
    HashValue(h, v.lastAimed);
}

void HashValue(K::Hasher& h, const MonsterIntent& v) {
    HashValue(h, static_cast<std::uint8_t>(v.aim));
    HashPlace(h, v.place);
    HashFlag(h, v.yaw.has_value());
    HashValue(h, v.yaw.value_or(0.0F));
    HashValue(h, v.turnLeft);
}

void HashValue(K::Hasher& h, const MonsterFooting& v) {
    HashValue(h, v.verticalVelocity);
    HashFlag(h, v.grounded);
    HashPlace(h, v.progressAt);
    HashValue(h, v.progressTick);
}

namespace {

constexpr float kFullTurn = 2.0F * std::numbers::pi_v<float>;
// How far over the ground its legs come before it has come forward: more than a body pressed at a wall trembles by.
constexpr float kProgressMetres = 0.05F;

using sim::OverGround;
using sim::YawTo;
bool Arrived(const Math::Vec3& feet, const Math::Vec3& place) { return OverGround(feet, place) <= sim::kArriveMetres; }

// ---- What it perceives

using Minds = K::Query<K::Write<MonsterBrain>, K::Read<MonsterBody>, K::Read<MonsterHealth>>;
using Shooters = K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<ShotRecord>>;

// A shot of this step: where it was fired from, how far it is heard, and what it struck.
struct ShotFired final {
    Math::Vec3 from{};
    float noiseMetres = 0.0F;
    K::EntityId struck = 0;
};

// Every step, though it thinks only now and then: a ShotRecord keeps a player's last shot alone. It is told where the
// shot was fired from, not who fired it: where the shooter goes from there it does not know.
K::SystemResult SenseMonsters(Minds minds, Shooters shooters, ActiveQuery active, HeldQuery held, ItemQuery items, K::Res<GameRules> rules,
                              K::Res<MatchInfo> info, K::Res<WT::Tick> tick) {
    if (!IsPlaying(*info, tick->value)) return {};
    std::vector<ShotFired> shots;
    shooters.ForEach([&](const K::EntityId id, const PlayerBody& body, const PlayerCombat& combat, const ShotRecord& record) {
        if (combat.lastShotTick != tick->value) return;
        const std::optional<Wielded> weapon = WieldedBy(*rules, active, held, items, id);
        shots.push_back({body.feet, weapon ? weapon->rules.noiseMetres : 0.0F, record.tick == tick->value ? record.target : K::EntityId{0}});
    });
    if (shots.empty()) return {};
    minds.ForEach([&](const K::EntityId id, K::Mut<MonsterBrain> mind, const MonsterBody& body, const MonsterHealth& health) {
        if (!health.Alive()) return;
        const float hearing = rules->brains[mind.Read().brain].hearing;
        // The nearest of those that struck it, and of those it hears.
        std::optional<Math::Vec3> struckFrom, heard;
        const auto nearer = [&](std::optional<Math::Vec3>& place, const Math::Vec3& from) {
            if (!place || Math::Distance(from, body.feet) < Math::Distance(*place, body.feet)) place = from;
        };
        for (const ShotFired& shot : shots) {
            if (shot.struck == id) nearer(struckFrom, shot.from);
            if (shot.noiseMetres > 0.0F && Math::Distance(shot.from, body.feet) <= shot.noiseMetres * hearing) nearer(heard, shot.from);
        }
        if (!struckFrom && !heard) return;
        MonsterBrain& knows = mind.Get();
        // Where whom it sees is it knows better. Else who struck it matters more than whom it hears, in the steps until
        // it thinks too.
        if (!knows.seesTarget && struckFrom) {
            knows.lastKnown = struckFrom;
        } else if (!knows.seesTarget && !knows.hurt) {
            knows.lastKnown = heard;
        }
        knows.heard = knows.heard || heard.has_value();
        knows.hurt = knows.hurt || struckFrom.has_value();
    });
    return {};
}

// (A player SeatPlayers has not seated, without a PlayerMotion, is not in the match.)
using Seen = K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<CharacterKindId>, K::With<PlayerMotion>>;

// Whose eyes look: a monster's.
struct Looker final {
    const sim::Brain& brain;
    const sim::BodySize& size;
    const MonsterBody& body;
};

// Whether it sees a living player: near enough, before it (atAnySide: whichever way it faces) and with nothing between
// their eyes. A crouched player's are lower, so a low wall hides one.
Base::Result<bool, P::Physics3dError> Sees(const Walls& walls, const Looker& looker, const PlayerBody& player, const sim::BodySize& size,
                                           const bool atAnySide) {
    const Math::Vec3 from = looker.body.feet + Math::Vec3{0.0F, looker.size.eyeHeight, 0.0F};
    const Math::Vec3 to = player.feet + Math::Vec3{0.0F, sim::EyeHeight(size, player.crouched != 0), 0.0F};
    if (Math::Distance(from, to) > looker.brain.sightMetres) return false;
    if (const std::optional<float> yaw = YawTo(from, to); yaw && !atAnySide) {
        const float aside = std::abs(Math::WrapRadians(*yaw - looker.body.yaw));
        if (aside > Math::DegreesToRadians(0.5F * looker.brain.sightDegrees)) return false;
    }
    return ClearBetween(walls, from, to);
}

// Looks for its target: the one it is after for as long as it sees it, else the nearest of those it sees (of equals the
// lowest id). One it saw when it last thought it sees at any side: stepping round it does not shake it off.
Base::Result<void, P::Physics3dError> Look(const Walls& walls, const GameRules& rules, const Seen& players, const Looker& looker,
                                           const std::uint64_t now, MonsterBrain& mind) {
    const PlayerCombat* target = players.Get<PlayerCombat>(mind.target);
    if (target == nullptr || target->life != sim::LifeState::Alive) {
        mind.target = 0;
        mind.seesTarget = false;
    }
    const auto sees = [&](const K::EntityId id, const bool atAnySide) {
        return Sees(walls, looker, *players.Get<PlayerBody>(id), KindOf(rules, *players.Get<CharacterKindId>(id)).bodySize, atAnySide);
    };
    K::EntityId found = 0;
    if (mind.target != 0) {
        auto still = sees(mind.target, mind.seesTarget);
        if (!still) return Base::Err(std::move(still).error());
        if (*still) found = mind.target;
    }
    if (found == 0) {
        float nearest = std::numeric_limits<float>::infinity();
        for (const K::EntityId id : players.Entities()) {
            if (id == mind.target || players.Get<PlayerCombat>(id)->life != sim::LifeState::Alive) continue;
            const float distance = Math::Distance(looker.body.feet, players.Get<PlayerBody>(id)->feet);
            if (!(distance < nearest)) continue;
            auto seen = sees(id, false);
            if (!seen) return Base::Err(std::move(seen).error());
            if (!*seen) continue;
            found = id;
            nearest = distance;
        }
    }
    mind.seesTarget = found != 0;
    if (found == 0) return {};
    mind.target = found;
    mind.seenTick = now;
    mind.lastKnown = players.Get<PlayerBody>(found)->feet;
    return {};
}

// Those of the living it sees when it has just looked, by ascending id: its target, and who is before it.
Base::Result<std::vector<Prey>, P::Physics3dError> SeenNow(const Walls& walls, const GameRules& rules, const Seen& players, const Looker& looker,
                                                           const MonsterBrain& mind) {
    std::vector<Prey> seen;
    for (const K::EntityId id : players.Entities()) {
        if (players.Get<PlayerCombat>(id)->life != sim::LifeState::Alive) continue;
        const PlayerBody& body = *players.Get<PlayerBody>(id);
        const character::CharacterDefinition& kind = KindOf(rules, *players.Get<CharacterKindId>(id));
        // (Look has told of the target.)
        bool sees = id == mind.target && mind.seesTarget;
        if (id != mind.target) {
            auto looked = Sees(walls, looker, body, kind.bodySize, false);
            if (!looked) return Base::Err(std::move(looked).error());
            sees = *looked;
        }
        if (sees) seen.push_back({id, UprightOf(kind, body)});
    }
    return seen;
}

// ---- What it decides

// What its legs are to do for the action decided.
MonsterIntent IntentOf(const sim::BrainDecision& decision, const MonsterBrain& mind, const MonsterIntent& before) {
    const auto toLastKnown = [&](const MonsterAim aim) { return mind.lastKnown ? MonsterIntent{.aim = aim, .place = *mind.lastKnown} : MonsterIntent{}; };
    return std::visit(Overloaded{[](const sim::Stand&) { return MonsterIntent{}; },
                                 // Turned as it is until the attack is over: who steps aside in its windup is not struck.
                                 [](const sim::Attack&) { return MonsterIntent{}; },
                                 [&](const sim::GoTo& go) {
                                     if (go.place == sim::BrainPlace::LastKnown) return toLastKnown(MonsterAim::Go);
                                     return MonsterIntent{.aim = MonsterAim::Go, .place = mind.home, .yaw = mind.homeYaw};
                                 },
                                 [&](const sim::FaceTarget&) { return toLastKnown(MonsterAim::Face); },
                                 [&](const sim::LookAround& look) {
                                     // Under way it turns on from where it is.
                                     return decision.begins ? MonsterIntent{.aim = MonsterAim::Turn, .turnLeft = look.turns * kFullTurn} : before;
                                 }},
                      decision.action);
}

using Thinkers = K::Query<K::Write<MonsterBrain>, K::Write<MonsterIntent>, K::Write<MonsterAct>, K::Read<MonsterFooting>, K::Read<MonsterBody>, K::Read<MonsterHealth>,
                          K::Read<CharacterKindId>>;

K::SystemResult ThinkMonsters(Thinkers thinkers, Seen players, Walls walls, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                              K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const auto nanos = static_cast<std::uint64_t>(time->delta);
    if (nanos == 0 || !IsPlaying(*info, now)) return {};
    std::optional<P::Physics3dError> failure;
    thinkers.ForEach([&](const K::EntityId id, K::Mut<MonsterBrain> cell, K::Mut<MonsterIntent> intent, K::Mut<MonsterAct> act, const MonsterFooting& footing,
                         const MonsterBody& body, const MonsterHealth& health, const CharacterKindId& kindId) {
        const sim::Brain& brain = rules->brains[cell.Read().brain];
        if (failure || !health.Alive() || (now + id) % sim::TicksFor(brain.thinkSeconds, nanos) != 0) return;
        MonsterBrain& mind = cell.Get();
        const character::CharacterDefinition& kind = KindOf(*rules, kindId);
        const Looker looker{brain, kind.bodySize, body};
        const Attacker attacker{kind, body};
        if (auto looked = Look(walls, *rules, players, looker, now, mind); !looked) {
            failure = std::move(looked).error();
            return;
        }
        // What it hears meanwhile it is told of once it is over.
        if (PhaseOf(kind, act.Read(), now, nanos) != AttackPhase::None) return;
        sim::BrainFacts facts{.tick = now, .stepNanos = nanos};
        facts.hasTarget = mind.target != 0;
        facts.seesTarget = mind.seesTarget;
        facts.seenTick = mind.seenTick;
        Quarry quarry;
        if (facts.hasTarget && mind.lastKnown) {
            sim::UprightBody target = UprightOf(KindOf(*rules, *players.Get<CharacterKindId>(mind.target)), *players.Get<PlayerBody>(mind.target));
            // (Seen, that is where it is.)
            target.feet = *mind.lastKnown;
            facts.targetDistance = sim::GapBetween(UprightOf(kind, body), target);
            if (facts.seesTarget) {
                quarry.target = Prey{mind.target, target};
                if (std::any_of(kind.attacks.begin(), kind.attacks.end(), [](const sim::MeleeAttack& one) { return one.aim == sim::AttackAim::Turns; })) {
                    auto seen = SeenNow(walls, *rules, players, looker, mind);
                    if (!seen) {
                        failure = std::move(seen).error();
                        return;
                    }
                    quarry.seen = std::move(*seen);
                }
                auto ready = ReadyAttacks(walls, attacker, mind.attackReady, quarry, now);
                if (!ready) {
                    failure = std::move(ready).error();
                    return;
                }
                facts.readyAttacks = std::move(*ready);
            }
        }
        facts.healthShare = static_cast<float>(health.hp) / static_cast<float>(kind.stats.maximumHp);
        facts.heard = std::exchange(mind.heard, false);
        facts.hurt = std::exchange(mind.hurt, false);
        facts.atLastKnown = !mind.lastKnown || Arrived(body.feet, *mind.lastKnown);
        facts.atHome = Arrived(body.feet, mind.home);
        facts.progressTick = footing.progressTick;
        const sim::BrainDecision decision = sim::Decide(brain, mind.standing, facts);
        mind.standing = decision.standing;
        *intent = IntentOf(decision, mind, intent.Read());
        if (const auto* attack = std::get_if<sim::Attack>(&decision.action)) {
            auto begun = BeginAttack(walls, *rules, attacker, attack->name, quarry, now, nanos, {mind.attackReady, mind.lastAimed}, act);
            if (!begun) failure = std::move(begun).error();
        }
    });
    if (failure) return PhysicsFailed(*failure);
    return {};
}

// ---- What its legs do

// The place to walk to next on the way to another: straight at it, whatever is between.
Math::Vec3 NextPoint(const Math::Vec3& destination) { return destination; }

// yaw turned toward wanted by most at most.
float Turned(const float yaw, const float wanted, const float most) {
    return Math::WrapRadians(yaw + std::clamp(Math::WrapRadians(wanted - yaw), -most, most));
}

using Walkers = K::Query<K::Write<MonsterBody>, K::Write<MonsterFooting>, K::Write<MonsterIntent>, K::Write<MonsterHealth>, K::Read<CharacterKindId>>;

K::SystemResult WalkMonsters(Walkers walkers, ItemQuery items, Walls walls, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                             K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const double seconds = static_cast<double>(time->delta) / 1e9;
    if (!(seconds > 0.0) || !IsPlaying(*info, now)) return {};
    const StatView view = ViewOf(*rules, items);
    std::optional<P::Physics3dError> failure;
    walkers.ForEach([&](const K::EntityId id, K::Mut<MonsterBody> bodyCell, K::Mut<MonsterFooting> footingCell, K::Mut<MonsterIntent> intent,
                        K::Mut<MonsterHealth> health, const CharacterKindId& kindId) {
        const character::CharacterDefinition& kind = KindOf(*rules, kindId);
        const bool alive = health.Read().Alive();
        // One killed in the air still comes down; under the arena it is out of the way.
        if (failure || !kind.movementAbility || (!alive && sim::BelowKillHeight(rules->arena, bodyCell.Read().feet.y))) return;
        const sim::Movement movement = FinalMovement(view, id, kindId);
        MonsterBody body = bodyCell.Read();
        const MonsterIntent wants = alive ? intent.Read() : MonsterIntent{};
        const float mostTurn = Math::DegreesToRadians(kind.movementAbility->turnDegreesPerSecond) * static_cast<float>(seconds);
        Walk walk{.gravity = movement.gravity, .stepHeight = movement.stepHeight};
        bool walks = false;
        switch (wants.aim) {
            case MonsterAim::Stand: break;
            case MonsterAim::Face: body.yaw = Turned(body.yaw, YawTo(body.feet, wants.place).value_or(body.yaw), mostTurn); break;
            case MonsterAim::Turn: {
                const float turn = std::min(mostTurn, wants.turnLeft);
                if (turn > 0.0F) {
                    body.yaw = Math::WrapRadians(body.yaw + turn);
                    intent->turnLeft -= turn;
                }
                break;
            }
            case MonsterAim::Go: {
                if (Arrived(body.feet, wants.place)) {
                    if (wants.yaw) body.yaw = Turned(body.yaw, *wants.yaw, mostTurn);
                    break;
                }
                const Math::Vec3 next = NextPoint(wants.place);
                const float to = YawTo(body.feet, next).value_or(body.yaw);
                body.yaw = Turned(body.yaw, to, mostTurn);
                // As fast as it faces its way: turned from it it turns on the spot, and does not circle what it goes to.
                const float ahead = std::max(std::cos(Math::WrapRadians(to - body.yaw)), 0.0F);
                walks = ahead > 0.0F;
                walk.displacement =
                    sim::ComputePlanarDisplacement(ahead, 0.0F, body.yaw, sim::MoveSpeed(movement, false), static_cast<float>(seconds));
                break;
            }
        }
        MonsterFooting& footing = footingCell.Get();
        Walker walker{.feet = body.feet, .verticalVelocity = footing.verticalVelocity, .grounded = footing.grounded};
        const WalkShape shape{sim::BodyHeight(kind.bodySize, false), kind.bodySize.radius};
        if (auto landed = WalkBody(walls, {rules->arena, rules->portalRooms}, shape, walker, walk, seconds); !landed) {
            failure = std::move(landed).error();
            return;
        }
        body.feet = walker.feet;
        footing.verticalVelocity = walker.verticalVelocity;
        footing.grounded = walker.grounded;
        if (!walks || OverGround(footing.progressAt, body.feet) >= kProgressMetres) {
            footing.progressAt = body.feet;
            footing.progressTick = now;
        }
        // Only a change is sent.
        if (!(body == bodyCell.Read())) *bodyCell = body;
        if (alive && sim::BelowKillHeight(rules->arena, body.feet.y)) {
            health->hp = 0;
            health->deathTick = now;
        }
    });
    if (failure) return PhysicsFailed(*failure);
    return {};
}

struct ThinkMonstersSystem final {
    static constexpr std::string_view kName = "ThinkMonsters";
};

} // namespace

void RegisterMonsterMinds(O::WorldSetup& setup) {
    A::AuthorityEntry authority(setup);
    authority.Component<MonsterBrain>("MonsterBrain", {.rollback = A::RollbackChoice::NoRollback});
    authority.Component<MonsterIntent>("MonsterIntent", {.rollback = A::RollbackChoice::NoRollback});
    authority.Component<MonsterFooting>("MonsterFooting", {.rollback = A::RollbackChoice::NoRollback});
    K::Registrar& r = setup.Registrar();
    const bool networked = Networked(setup);
    // Writers of decision data that does not roll back: never resimulated (as SpawnMonsters).
    const std::string update(O::DefaultSchedules::update);
    K::SystemOptions think = FixedSystem(std::string(ThinkMonstersSystem::kName), update,
                                         {MovePlayersSystem{}, SpawnMonstersSystem{}, RemoveMonstersSystem{}}, networked);
    RB::RollbackEntry(setup).SkipDuringResimulation(think);
    r.AddSystem<&ThinkMonsters>(std::move(think));
    K::SystemOptions walk = FixedSystem("WalkMonsters", update, {ThinkMonstersSystem{}}, networked);
    RB::RollbackEntry(setup).SkipDuringResimulation(walk);
    r.AddSystem<&WalkMonsters>(std::move(walk));
    // Before what moves the shooter and what is in its hand: it hears the shot from where, and of what, it was.
    K::SystemOptions sense = FixedSystem("SenseMonsters", std::string(O::DefaultSchedules::postUpdate), {StrikePlayersSystem{}}, networked);
    sense.mounts.front().before = {RespawnPlayersSystem{}, ItemMoveSet{}};
    RB::RollbackEntry(setup).SkipDuringResimulation(sense);
    r.AddSystem<&SenseMonsters>(std::move(sense));
}

} // namespace object_fps_pvp::world
