#include "object_fps_pvp/world/MonsterMind.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"
#include "object_fps_pvp/sim/Movement.hpp"
#include "object_fps_pvp/sim/PlanarMovement.hpp"
#include "object_fps_pvp/world/Areas.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/MonsterCrowd.hpp"
#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "object_fps_pvp/world/WalkBody.hpp"
#include "world/Overloaded.hpp"
#include "world/Wielding.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Result.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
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

void HashValue(K::Hasher& h, const MonsterMood& v) { HashValue(h, v.mood); }

namespace {

constexpr float kFullTurn = 2.0F * std::numbers::pi_v<float>;
// How far over the ground its legs come before it has come forward: more than a body pressed at a wall trembles by.
constexpr float kProgressMetres = 0.05F;

using sim::OverGround;
using sim::YawTo;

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
// shot was fired from, not who fired it: where the shooter goes from there it does not know. One of an area (AreaAt) knows
// nothing of a shot fired from outside it.
K::SystemResult SenseMonsters(Minds minds, Shooters shooters, Areas areas, ActiveQuery active, HeldQuery held, ItemQuery items, K::Res<GameRules> rules,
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
        const Area* const area = AreaAt(areas, mind.Read().home);
        // The nearest of those that struck it, and of those it hears.
        std::optional<Math::Vec3> struckFrom, heard;
        const auto nearer = [&](std::optional<Math::Vec3>& place, const Math::Vec3& from) {
            if (!place || Math::Distance(from, body.feet) < Math::Distance(*place, body.feet)) place = from;
        };
        for (const ShotFired& shot : shots) {
            if (area != nullptr && !area->Holds(shot.from)) continue;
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
    // Its area (nullptr: none), out of which it sees nobody.
    const Area* area = nullptr;
};

// Whether it sees a living player: in its area, near enough, before it (atAnySide: whichever way it faces) and with nothing between
// their eyes. A crouched player's are lower, so a low wall hides one.
Base::Result<bool, P::Physics3dError> Sees(const Sightlines& walls, const Looker& looker, const PlayerBody& player, const sim::BodySize& size,
                                           const bool atAnySide) {
    if (looker.area != nullptr && !looker.area->Holds(player.feet)) return false;
    const Math::Vec3 from = looker.body.feet + Math::Vec3{0.0F, looker.size.eyeHeight, 0.0F};
    const Math::Vec3 to = player.feet + Math::Vec3{0.0F, sim::EyeHeight(size, player.crouched != 0), 0.0F};
    if (Math::Distance(from, to) > looker.brain.sightMetres) return false;
    if (const std::optional<float> yaw = YawTo(from, to); yaw && !atAnySide) {
        const float aside = std::abs(Math::WrapRadians(*yaw - looker.body.yaw));
        if (aside > Math::DegreesToRadians(0.5F * looker.brain.sightDegrees)) return false;
    }
    return ClearBetween(walls, from, to);
}

// Those of the living it sees, by ascending id: all that a monster is told of whom it sees. Its target, if it saw it when
// it last thought, it sees at any side: stepping round it does not shake it off.
Base::Result<std::vector<Prey>, P::Physics3dError> SeenNow(const Sightlines& walls, const GameRules& rules, const Seen& players, const Looker& looker,
                                                           const MonsterBrain& mind) {
    std::vector<Prey> seen;
    for (const K::EntityId id : players.Entities()) {
        if (players.Get<PlayerCombat>(id)->life != sim::LifeState::Alive) continue;
        const PlayerBody& body = *players.Get<PlayerBody>(id);
        const character::CharacterDefinition& kind = KindOf(rules, *players.Get<CharacterKindId>(id));
        auto sees = Sees(walls, looker, body, kind.bodySize, id == mind.target && mind.seesTarget);
        if (!sees) return Base::Err(std::move(sees).error());
        if (*sees) seen.push_back({id, UprightOf(kind, body)});
    }
    return seen;
}

// Its target from those it sees: the one it is after for as long as it sees it, else the nearest (of equals the lowest
// id). One it does not see it is still after, until it sees another or that one is dead or gone.
void ChooseTarget(const Seen& players, const std::vector<Prey>& seen, const MonsterBody& body, const std::uint64_t now, MonsterBrain& mind) {
    const PlayerCombat* before = players.Get<PlayerCombat>(mind.target);
    if (before == nullptr || before->life != sim::LifeState::Alive) mind.target = 0;
    mind.seesTarget = !seen.empty();
    if (seen.empty()) return;
    auto found = std::find_if(seen.begin(), seen.end(), [&](const Prey& prey) { return prey.id == mind.target; });
    if (found == seen.end()) {
        found = std::min_element(seen.begin(), seen.end(), [&](const Prey& a, const Prey& b) {
            return Math::Distance(body.feet, a.body.feet) < Math::Distance(body.feet, b.body.feet);
        });
    }
    mind.target = found->id;
    mind.seenTick = now;
    mind.lastKnown = found->body.feet;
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

using Thinkers = K::Query<K::Write<MonsterBrain>, K::Write<MonsterIntent>, K::Write<MonsterAct>, K::Write<MonsterMood>, K::Read<MonsterFooting>, K::Read<MonsterRoute>, K::Read<MonsterBody>,
                          K::Read<MonsterHealth>, K::Read<CharacterKindId>>;

K::SystemResult ThinkMonsters(Thinkers thinkers, Seen players, Areas areas, Sightlines walls, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                              K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const auto nanos = static_cast<std::uint64_t>(time->delta);
    if (nanos == 0 || !IsPlaying(*info, now)) return {};
    std::optional<P::Physics3dError> failure;
    thinkers.ForEach([&](const K::EntityId id, K::Mut<MonsterBrain> cell, K::Mut<MonsterIntent> intent, K::Mut<MonsterAct> act, K::Mut<MonsterMood> mood,
                         const MonsterFooting& footing, const MonsterRoute& route, const MonsterBody& body, const MonsterHealth& health, const CharacterKindId& kindId) {
        const sim::Brain& brain = rules->brains[cell.Read().brain];
        if (failure || !health.Alive() || (now + id) % sim::TicksFor(brain.thinkSeconds, nanos) != 0) return;
        MonsterBrain& mind = cell.Get();
        const character::CharacterDefinition& kind = KindOf(*rules, kindId);
        const Attacker attacker{kind, body};
        auto seen = SeenNow(walls, *rules, players, {brain, kind.bodySize, body, AreaAt(areas, mind.home)}, mind);
        if (!seen) {
            failure = std::move(seen).error();
            return;
        }
        ChooseTarget(players, *seen, body, now, mind);
        // What it hears meanwhile it is told of once it is over.
        if (PhaseOf(kind, act.Read(), now, nanos) != AttackPhase::None) return;
        sim::BrainFacts facts{.tick = now, .stepNanos = nanos};
        facts.hasTarget = mind.target != 0;
        facts.seesTarget = mind.seesTarget;
        facts.seenTick = mind.seenTick;
        if (facts.hasTarget && mind.lastKnown) {
            sim::UprightBody target = UprightOf(KindOf(*rules, *players.Get<CharacterKindId>(mind.target)), *players.Get<PlayerBody>(mind.target));
            // (Seen, that is where it is.)
            target.feet = *mind.lastKnown;
            facts.targetDistance = sim::GapBetween(UprightOf(kind, body), target);
        }
        const Quarry quarry{mind.target, std::move(*seen)};
        auto ready = ReadyAttacks(walls, attacker, mind.attackReady, quarry, now);
        if (!ready) {
            failure = std::move(ready).error();
            return;
        }
        facts.readyAttacks = std::move(*ready);
        facts.healthShare = static_cast<float>(health.hp) / static_cast<float>(kind.stats.maximumHp);
        facts.heard = std::exchange(mind.heard, false);
        facts.hurt = std::exchange(mind.hurt, false);
        const float height = sim::BodyHeight(kind.bodySize, false);
        facts.atLastKnown = !mind.lastKnown || HasArrived(route, body.feet, height, *mind.lastKnown);
        facts.atHome = HasArrived(route, body.feet, height, mind.home);
        facts.progressTick = footing.progressTick;
        const sim::BrainDecision decision = sim::Decide(brain, mind.standing, facts);
        mind.standing = decision.standing;
        *intent = IntentOf(decision, mind, intent.Read());
        const MonsterMood said{sim::MoodNumber(kind.moods, decision.mood)};
        GYO_ASSERT((said.mood != 0 || decision.mood.empty()) && "a spawn's character has every mood its brain names (ParseMonsterSpawn)");
        if (!(mood.Read() == said)) *mood = said;
        if (const auto* attack = std::get_if<sim::Attack>(&decision.action)) {
            auto begun = BeginAttack(walls, *rules, attacker, attack->name, quarry, now, nanos, {mind.attackReady, mind.lastAimed}, act);
            if (!begun) failure = std::move(begun).error();
        }
    });
    if (failure) return PhysicsFailed(*failure);
    return {};
}

// ---- What its legs do

// yaw turned toward wanted by most at most.
float Turned(const float yaw, const float wanted, const float most) {
    return Math::WrapRadians(yaw + std::clamp(Math::WrapRadians(wanted - yaw), -most, most));
}

// Every monster there is: those that do not walk stand in the way too.
using Bodies = K::Query<K::Write<MonsterBody>, K::Write<MonsterHealth>, K::Read<CharacterKindId>>;
using Legs = K::Query<K::Write<MonsterFooting>, K::Write<MonsterIntent>, K::Read<MonsterRoute>>;

// The living monsters as they stand.
std::vector<CrowdBody> CrowdOf(const Bodies& bodies, const Legs& legs, const GameRules& rules) {
    std::vector<CrowdBody> crowd;
    for (const K::EntityId id : bodies.Entities()) {
        if (!bodies.Get<MonsterHealth>(id)->Alive()) continue;
        const character::CharacterDefinition& kind = KindOf(rules, *bodies.Get<CharacterKindId>(id));
        const MonsterIntent* wants = legs.Get<MonsterIntent>(id);
        const MonsterRoute* route = legs.Get<MonsterRoute>(id);
        const Math::Vec3& feet = bodies.Get<MonsterBody>(id)->feet;
        const float height = sim::BodyHeight(kind.bodySize, false);
        CrowdStance stance = CrowdStance::Fixed;
        if (kind.movementAbility && wants != nullptr && route != nullptr) {
            const bool goes = wants->aim == MonsterAim::Go && !route->ended && !HasArrived(*route, feet, height, wants->place);
            stance = goes ? CrowdStance::Goes : CrowdStance::Stands;
        }
        crowd.push_back({id, feet, height, kind.bodySize.radius, stance});
    }
    return crowd;
}

// push, no farther than most.
sim::GroundPoint AtMost(const sim::GroundPoint& push, const float most) {
    const float length = std::hypot(push.x, push.z);
    return length > most ? sim::GroundPoint{push.x * most / length, push.z * most / length} : push;
}

K::SystemResult WalkMonsters(Bodies bodies, Legs legs, ItemQuery items, Walls walls, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                             K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const double seconds = static_cast<double>(time->delta) / 1e9;
    if (!(seconds > 0.0) || !IsPlaying(*info, now)) return {};
    const StatView view = ViewOf(*rules, items);
    // As they stand before any of them walks: who comes first gains nothing.
    const std::vector<CrowdBody> crowd = CrowdOf(bodies, legs, *rules);
    const std::vector<sim::GroundPoint> pushes = PushedApart(crowd);
    std::optional<P::Physics3dError> failure;
    legs.ForEach([&](const K::EntityId id, K::Mut<MonsterFooting> footingCell, K::Mut<MonsterIntent> intent, const MonsterRoute& route) {
        if (failure) return;
        K::Mut<MonsterBody> bodyCell = bodies.GetMut<MonsterBody>(id);
        K::Mut<MonsterHealth> health = bodies.GetMut<MonsterHealth>(id);
        const CharacterKindId kindId = *bodies.Get<CharacterKindId>(id);
        const character::CharacterDefinition& kind = KindOf(*rules, kindId);
        const bool alive = health.Read().Alive();
        // One killed in the air still comes down; under the arena it is out of the way.
        if (!kind.movementAbility || (!alive && sim::BelowKillHeight(rules->arena, bodyCell.Read().feet.y))) return;
        // Nothing gives a monster an effect, and it uses no item: only players have BodyEffects and ItemUse.
        const sim::Movement movement = FinalMovement(view, id, kindId, nullptr, nullptr);
        MonsterBody body = bodyCell.Read();
        const WalkShape shape{sim::BodyHeight(kind.bodySize, false), kind.bodySize.radius};
        const MonsterIntent wants = alive ? intent.Read() : MonsterIntent{};
        const auto step = static_cast<float>(seconds);
        const float mostTurn = Math::DegreesToRadians(kind.movementAbility->turnDegreesPerSecond) * step;
        const float speed = sim::MoveSpeed(movement, false);
        Walk walk{.gravity = movement.gravity, .stepHeight = movement.stepHeight};
        // Whether it walks, and whether it is as near as it gets to a place it is not at: there it does not come forward.
        bool walks = false, held = false;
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
                if (HasArrived(route, body.feet, shape.height, wants.place)) {
                    // Kept from the place by who stands there, it looks to it.
                    const bool there = OverGround(body.feet, wants.place) <= sim::kArriveMetres;
                    const std::optional<float> to = wants.yaw || there ? wants.yaw : YawTo(body.feet, wants.place);
                    if (to) body.yaw = Turned(body.yaw, *to, mostTurn);
                    break;
                }
                const std::optional<Math::Vec3> next = NextPoint(route, wants.place);
                const float to = YawTo(body.feet, next.value_or(wants.place)).value_or(body.yaw);
                body.yaw = Turned(body.yaw, to, mostTurn);
                if (!next) {
                    held = !route.waitsSince;
                    break;
                }
                // As fast as it faces its way: turned from it it turns on the spot, and does not circle what it goes to.
                const float ahead = std::max(std::cos(Math::WrapRadians(to - body.yaw)), 0.0F);
                walks = ahead > 0.0F;
                // And not over the point: a long step would go back and forth over it.
                walk.displacement = sim::ComputePlanarDisplacement(ahead, 0.0F, body.yaw, std::min(speed, OverGround(body.feet, *next) / step), step);
                break;
            }
        }
        if (alive) {
            const auto self = static_cast<std::size_t>(std::ranges::find(crowd, id, &CrowdBody::id) - crowd.begin());
            const sim::GroundPoint own = ShortOfOthers(crowd, self, {walk.displacement.x, walk.displacement.z}), push = AtMost(pushes.at(self), speed * step);
            walk.displacement = {own.x + push.x, own.z + push.z};
        }
        MonsterFooting& footing = footingCell.Get();
        Walker walker{.feet = body.feet, .verticalVelocity = footing.verticalVelocity, .grounded = footing.grounded};
        if (auto landed = WalkBody(walls, {rules->arena, rules->portalRooms}, shape, walker, walk, seconds); !landed) {
            failure = std::move(landed).error();
            return;
        }
        body.feet = walker.feet;
        footing.verticalVelocity = walker.verticalVelocity;
        footing.grounded = walker.grounded;
        if (!held && (!walks || OverGround(footing.progressAt, body.feet) >= kProgressMetres)) {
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
    K::SystemOptions walk = FixedSystem("WalkMonsters", update, {ThinkMonstersSystem{}, RouteMonstersSystem{}}, networked);
    RB::RollbackEntry(setup).SkipDuringResimulation(walk);
    r.AddSystem<&WalkMonsters>(std::move(walk));
    // Before what moves the shooter and what is in its hand: it hears the shot from where, and of what, it was.
    K::SystemOptions sense = FixedSystem("SenseMonsters", std::string(O::DefaultSchedules::postUpdate), {StrikePlayersSystem{}}, networked);
    sense.mounts.front().before = {RespawnPlayersSystem{}, ItemMoveSet{}};
    RB::RollbackEntry(setup).SkipDuringResimulation(sense);
    r.AddSystem<&SenseMonsters>(std::move(sense));
}

void RegisterMonsterMoods(O::WorldSetup& setup) {
    A::AuthorityEntry(setup).Component<MonsterMood>("MonsterMood", {.rollback = A::RollbackChoice::NoRollback});
    if (!Networked(setup)) return;
    N::NetEntry(setup).Replicate<MonsterMood>("MonsterMood", N::Codec<MonsterMood>{[](N::NetWriter& w, const MonsterMood& v) { w.Value(v.mood); },
                                                                                   [](N::NetReader& r, MonsterMood& v) { return r.Value(v.mood); }, 1});
}

} // namespace object_fps_pvp::world
