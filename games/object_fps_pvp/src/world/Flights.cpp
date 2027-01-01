#include "object_fps_pvp/world/Flights.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/Flight.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/RoundReport.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "world/Hurting.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/SpatialQuery.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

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
void WritePlace(N::NetWriter& w, const Math::Vec3& v) {
    for (const float value : {v.x, v.y, v.z}) w.Value(value);
}
bool ReadPlace(N::NetReader& r, Math::Vec3& v) { return r.Value(v.x) && r.Value(v.y) && r.Value(v.z); }
} // namespace

void HashValue(K::Hasher& h, const Flight& v) {
    HashValue(h, v.kind);
    HashValue(h, v.by);
    HashValue(h, v.leaves);
    HashPlace(h, v.from);
    HashPlace(h, v.velocity);
}

void HashValue(K::Hasher& h, const FlightEnd& v) {
    HashValue(h, v.tick);
    HashPlace(h, v.at);
    HashValue(h, static_cast<std::uint8_t>(v.why));
}

void HashValue(K::Hasher& h, const BoltAim& v) {
    HashValue(h, v.target);
    HashValue(h, static_cast<std::uint8_t>(v.feet.has_value()));
    if (v.feet) HashPlace(h, *v.feet);
    HashPlace(h, v.place);
    HashValue(h, v.radius);
    HashPlace(h, v.velocity);
}

std::vector<FlightKind> FlightKindsOf(const character::CharacterTable& characters) {
    std::vector<FlightKind> flights;
    for (std::size_t kind = 0; kind < characters.kinds.size(); ++kind) {
        const std::vector<sim::MeleeAttack>& attacks = characters.kinds[kind].attacks;
        for (std::size_t i = 0; i < attacks.size(); ++i) {
            if (attacks[i].bolt) flights.push_back({static_cast<std::uint8_t>(kind), static_cast<std::uint8_t>(i)});
        }
    }
    return flights;
}

Math::Vec3 FlightAt(const Flight& flight, const std::uint64_t tick, const std::uint64_t stepNanoseconds) {
    return sim::FlownTo(flight.from, flight.velocity, tick > flight.leaves ? tick - flight.leaves : 0, stepNanoseconds);
}

namespace {

// ---- Aiming

// Over the ground in one step nobody walks so far: a new life, or through a doorway.
constexpr float kTeleportMetres = 0.5F;

using Aimers = K::Query<K::Write<BoltAim>, K::Write<MonsterIntent>, K::Read<MonsterAct>, K::Read<MonsterBrain>, K::Read<MonsterBody>, K::Read<MonsterHealth>,
                        K::Read<CharacterKindId>>;

// What it sees of whom it aims at in this step: the middle of the body, or the eyes over what hides that.
Base::Result<void, P::Physics3dError> Follow(const Sightlines& walls, const GameRules& rules, const SeenPlayers& players, const Math::Vec3& eyes,
                                             const double seconds, BoltAim& aim) {
    aim.velocity = {};
    if (aim.target == 0) return {};
    const PlayerBody& body = *players.Get<PlayerBody>(aim.target);
    const character::CharacterDefinition& kind = KindOf(rules, *players.Get<CharacterKindId>(aim.target));
    // (Every step, in view or not: one who comes out again has not run all that way in one.)
    Math::Vec3 moved = aim.feet ? body.feet - *aim.feet : Math::Vec3{};
    moved.y = 0.0F;
    aim.feet = body.feet;
    const bool crouched = body.crouched != 0;
    for (const float height : {0.5F * sim::BodyHeight(kind.bodySize, crouched), sim::EyeHeight(kind.bodySize, crouched)}) {
        const Math::Vec3 place = body.feet + Math::Vec3{0.0F, height, 0.0F};
        auto clear = ClearBetween(walls, eyes, place);
        if (!clear) return Base::Err(std::move(clear).error());
        if (!*clear) continue;
        aim.place = place;
        aim.radius = kind.bodySize.radius;
        if (Math::Length(moved) <= kTeleportMetres) aim.velocity = moved * static_cast<float>(1.0 / seconds);
        break;
    }
    return {};
}

std::uint16_t FlightKindOf(const GameRules& rules, const CharacterKindId kind, const MonsterAct& act) {
    const auto found = std::ranges::find_if(rules.flights, [&](const FlightKind& one) { return one.character == kind.value && one.attack == act.attack; });
    GYO_ASSERT(found != rules.flights.end() && "every bolt of the characters is a kind of flight (FlightKindsOf)");
    return static_cast<std::uint16_t>(found - rules.flights.begin());
}

// Each monster in the windup of a bolt, by ascending id, until its way is chosen. From then on its legs are left as they
// are: turned to where it throws, not to whom, until the attack is over.
K::SystemResult AimBolts(Aimers aimers, SeenPlayers players, Areas areas, Sightlines walls, K::Res<GameRules> rules, K::Res<MatchInfo> info,
                         K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time, K::Spawn<K::Bundle<Flight>> spawn) {
    const std::uint64_t now = tick->value;
    const auto nanos = static_cast<std::uint64_t>(time->delta);
    if (nanos == 0 || !IsPlaying(*info, now)) return {};
    for (const K::EntityId id : aimers.Entities()) {
        const CharacterKindId kindId = *aimers.Get<CharacterKindId>(id);
        const character::CharacterDefinition& kind = KindOf(*rules, kindId);
        const MonsterAct& act = *aimers.Get<MonsterAct>(id);
        if (!aimers.Get<MonsterHealth>(id)->Alive() || PhaseOf(kind, act, now, nanos) != AttackPhase::Windup) continue;
        const sim::MeleeAttack& attack = kind.attacks[act.attack];
        const sim::AttackSteps steps = sim::StepsOf(attack, nanos);
        const std::uint64_t passed = now - act.since;
        if (!attack.bolt || passed > steps.locks) continue;
        const MonsterBrain& mind = *aimers.Get<MonsterBrain>(id);
        const MonsterBody& body = *aimers.Get<MonsterBody>(id);
        BoltAim aim = passed == 0 ? BoltAim{.target = mind.target} : *aimers.Get<BoltAim>(id);
        if (const PlayerCombat* combat = players.Get<PlayerCombat>(aim.target); combat == nullptr || combat->life != sim::LifeState::Alive) {
            // Dead or gone. Nobody else in view: to where it last saw that one.
            auto other = NearestSeen(walls, *rules, areas, players, mind, kind.bodySize, body, {.tick = now, .stepNanos = nanos});
            if (!other) return PhysicsFailed(other.error());
            aim.target = *other;
            aim.feet.reset();
        }
        const Math::Vec3 eyes = body.feet + Math::Vec3{0.0F, kind.bodySize.eyeHeight, 0.0F};
        if (auto followed = Follow(walls, *rules, players, eyes, static_cast<double>(nanos) / 1e9, aim); !followed) return PhysicsFailed(followed.error());
        if (passed == steps.locks) {
            const sim::Flies& flies = attack.bolt->flies;
            const Math::Vec3 from = body.feet + Math::Vec3{0.0F, flies.fromHeightMetres, 0.0F};
            const double wait = static_cast<double>((steps.strike - steps.locks) * nanos) / 1e9;
            const Math::Vec3 meets = sim::MeetingPlace(from, flies.metresPerSecond, wait, aim.place, aim.velocity * attack.bolt->lead);
            // Who runs at it is past it by then, and stops before it all the same: not behind itself.
            aim.place = sim::AtLeastAhead(meets, body.feet, sim::YawTo(body.feet, aim.place).value_or(body.yaw), kind.bodySize.radius + aim.radius);
            auto thrown = spawn.New(Flight{.kind = FlightKindOf(*rules, kindId, act),
                                           .by = id,
                                           .leaves = act.since + steps.strike,
                                           .from = from,
                                           .velocity = Math::Normalize(aim.place - from) * flies.metresPerSecond});
            if (!thrown) return Base::Err(std::move(thrown).error());
        }
        *aimers.GetMut<MonsterIntent>(id) = MonsterIntent{.aim = MonsterAim::Face, .place = aim.place};
        *aimers.GetMut<BoltAim>(id) = aim;
    }
    return {};
}

// ---- Flying

// How long one that has ended stays.
constexpr double kEndedSeconds = 1.0;

// What stops it, and how far along its way through the step.
struct Met final {
    float metres = 0.0F;
    FlightStop why;
    // (Of a player.)
    K::EntityId player = 0;
};

// What a ball meets first along a way (a direction of unit length) of a step. Of two at once what is no player, then the
// player of the lower id.
Base::Result<std::optional<Met>, P::Physics3dError> MeetsFirst(const Sightlines& walls, const GameRules& rules, const Struck& players, const Math::Ray& way,
                                                               const float length, const float radius) {
    std::optional<Met> first;
    const auto meets = [&](const Met& met) {
        if (met.metres <= length && (!first || met.metres < first->metres)) first = met;
    };
    auto wall = P::CastShape(walls, P::Shape{P::Ball{radius}}, P::Pose{way.origin, {}}, way.direction * length, P::ShapeCastOptions{});
    if (!wall) return Base::Err(std::move(wall).error());
    if (*wall) meets({(*wall)->hit.time * length, FlightStop::Wall});
    // (Its lowest point: it does not sink in before it stops.)
    if (const auto floor = FloorAlong(rules, {way.origin - Math::Vec3{0.0F, radius, 0.0F}, way.direction})) meets({*floor, FlightStop::Wall});
    if (const auto doorway = rules.portalRooms.Ahead(way, length)) meets({doorway->distance, FlightStop::Wall});
    for (const K::EntityId player : players.Entities()) {
        if (players.Get<PlayerCombat>(player)->life != sim::LifeState::Alive) continue;
        // (A ball meets a body where its middle meets one as much wider.)
        P::Capsule body = BodyCapsule(KindOf(rules, *players.Get<CharacterKindId>(player)).bodySize, *players.Get<PlayerBody>(player));
        body.radius += radius;
        if (const auto hit = P::CastRay(P::Shape{body}, P::Pose{}, way, length)) meets({hit->t, FlightStop::Player, player});
    }
    return first;
}

// Each that is under way, by ascending id. Who threw it counts until it has left: the step it leaves in is still the
// attack's, which a death in that step stops (as StrikePlayers).
K::SystemResult FlyThings(K::Query<K::Read<Flight>, K::Without<FlightEnd>> flights, K::Query<K::Read<FlightEnd>> ended, K::Query<K::Read<MonsterHealth>> throwers,
                          Struck players, Harm harm, Sightlines walls, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                          K::Res<WT::ActiveTime> time, K::CommandsFor<K::Inserts<FlightEnd>, K::Removes<>> commands, K::Despawn despawn) {
    const std::uint64_t now = tick->value;
    const auto nanos = static_cast<std::uint64_t>(time->delta);
    if (nanos == 0) return {};
    ended.ForEach([&](const K::EntityId id, const FlightEnd& end) {
        if (now >= end.tick + sim::TicksFor(kEndedSeconds, nanos)) despawn.Entity(id);
    });
    for (const K::EntityId id : flights.Entities()) {
        const Flight& flight = *flights.Get<Flight>(id);
        const Math::Vec3 before = FlightAt(flight, now - 1, nanos), at = FlightAt(flight, now, nanos);
        if (!IsPlaying(*info, now) || sim::BelowKillHeight(rules->arena, at.y)) {
            commands.Insert(id, FlightEnd{now, at, FlightStop::Spent});
            continue;
        }
        if (now <= flight.leaves) {
            const MonsterHealth* thrower = throwers.Get<MonsterHealth>(flight.by);
            if (thrower == nullptr || !thrower->Alive()) commands.Insert(id, FlightEnd{now, flight.from, FlightStop::NotLeft});
            continue;
        }
        const FlightKind& kind = rules->flights[flight.kind];
        const sim::MeleeAttack& attack = rules->characters.Of(kind.character).attacks[kind.attack];
        const sim::Flies& flies = attack.bolt->flies;
        // (Rounded, the step before may end a hair beyond: then nothing is left, and it ends here.)
        const float left = std::max(flies.metres - Math::Distance(flight.from, before), 0.0F);
        const float length = std::min(Math::Distance(before, at), left);
        const Math::Ray way{before, Math::Normalize(flight.velocity)};
        auto met = MeetsFirst(walls, *rules, players, way, length, flies.radiusMetres);
        if (!met) return PhysicsFailed(met.error());
        if (*met) {
            commands.Insert(id, FlightEnd{now, before + way.direction * (*met)->metres, (*met)->why});
            // (Where nothing hurts the players it stops at one all the same.)
            if ((*met)->why == FlightStop::Player && rules->tables.harm.playersTakeDamage) {
                TakeAttack(harm, *rules, players, (*met)->player, flight.by, attack, now, nanos);
            }
        } else if (length >= left) {
            commands.Insert(id, FlightEnd{now, before + way.direction * length, FlightStop::Spent});
        }
    }
    return {};
}

N::Codec<Flight> FlightCodec() {
    return {[](N::NetWriter& w, const Flight& v) {
                w.Value(v.kind);
                w.Value(v.by);
                w.Value(v.leaves);
                WritePlace(w, v.from);
                WritePlace(w, v.velocity);
            },
            [](N::NetReader& r, Flight& v) {
                return r.Value(v.kind) && r.Value(v.by) && r.Value(v.leaves) && ReadPlace(r, v.from) && ReadPlace(r, v.velocity);
            },
            1};
}

N::Codec<FlightEnd> FlightEndCodec() {
    return {[](N::NetWriter& w, const FlightEnd& v) {
                w.Value(v.tick);
                WritePlace(w, v.at);
                w.Value(static_cast<std::uint8_t>(v.why));
            },
            [](N::NetReader& r, FlightEnd& v) {
                std::uint8_t why = 0;
                if (!r.Value(v.tick) || !ReadPlace(r, v.at) || !r.Value(why) || why > static_cast<std::uint8_t>(FlightStop::NotLeft)) return false;
                v.why = static_cast<FlightStop>(why);
                return true;
            },
            1};
}

} // namespace

void RegisterFlights(O::WorldSetup& setup) {
    const bool networked = Networked(setup);
    A::AuthorityEntry authority(setup);
    authority.Component<Flight>("Flight", {.rollback = A::RollbackChoice::NoRollback});
    authority.Component<FlightEnd>("FlightEnd", {.rollback = A::RollbackChoice::NoRollback});
    authority.Component<BoltAim>("BoltAim", {.rollback = A::RollbackChoice::NoRollback});
    if (networked) {
        N::NetEntry net(setup);
        net.Replicate<Flight>("Flight", FlightCodec());
        net.Replicate<FlightEnd>("FlightEnd", FlightEndCodec());
    }
    K::Registrar& r = setup.Registrar();
    // Writers of decision data that does not roll back: never resimulated (as StrikePlayers).
    K::SystemOptions aim = FixedSystem("AimBolts", std::string(O::DefaultSchedules::update), {ThinkMonstersSystem{}}, networked);
    aim.mounts.front().before = {RouteMonstersSystem{}, WalkMonstersSystem{}};
    RB::RollbackEntry(setup).SkipDuringResimulation(aim);
    r.AddSystem<&AimBolts>(std::move(aim));
    K::SystemOptions fly = FixedSystem("FlyThings", std::string(O::DefaultSchedules::postUpdate), {StrikePlayersSystem{}}, networked);
    // Before all that goes by who died in this step.
    fly.mounts.front().before = {TallyRoundsSystem{}, RespawnPlayersSystem{}, ItemMoveSet{}};
    RB::RollbackEntry(setup).SkipDuringResimulation(fly);
    r.AddSystem<&FlyThings>(std::move(fly));
}

} // namespace object_fps_pvp::world
