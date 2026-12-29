// Whether an own shot killed (client/HitMarks.hpp): from the states the Match judged and sent. Pure.
#include <doctest/doctest.h>

#include "object_fps_pvp/client/HitMarks.hpp"

namespace {
namespace PW = object_fps_pvp::world;
namespace sim = object_fps_pvp::sim;
using object_fps_pvp::client::KilledBy;

constexpr GYO::Kernel::EntityId kShooter = 3;
constexpr GYO::Kernel::EntityId kVictim = 5;
constexpr std::uint64_t kTick = 400;
// Any two parts: who killed does not ask which.
constexpr sim::HitPart kPart{1};
constexpr sim::HitPart kOtherPart{2};

PW::ShotRecord ShotAt(const GYO::Kernel::EntityId target, const sim::ShotHitKind kind) {
    PW::ShotRecord shot;
    shot.tick = kTick;
    shot.kind = kind;
    shot.target = target;
    return shot;
}
PW::PlayerCombat Died(const std::uint64_t tick) {
    PW::PlayerCombat combat;
    combat.life = sim::LifeState::Dead;
    combat.lifeTick = tick;
    return combat;
}
// A life's hits, the last at tick by attacker.
PW::HitLog HitBy(const GYO::Kernel::EntityId attacker, const std::uint64_t tick) {
    PW::HitLog hits;
    hits.hits = {PW::Hit{tick - 20, 9, kPart}, PW::Hit{tick - 10, attacker, kOtherPart}, PW::Hit{tick, attacker, kPart}};
    return hits;
}
} // namespace

TEST_CASE("client: hit marks: a player that died at the shot's tick by the shooter's hit is the shooter's kill") {
    const PW::ShotRecord shot = ShotAt(kVictim, sim::ShotHitKind::Body);
    const PW::PlayerCombat dead = Died(kTick);
    const PW::HitLog mine = HitBy(kShooter, kTick);
    CHECK_MESSAGE(KilledBy(kShooter, shot, &dead, &mine, nullptr, nullptr), "[pvp-kill-player]");
    // Another's hit in the same step took its last health: not the shooter's kill.
    const PW::HitLog theirs = HitBy(9, kTick);
    CHECK_MESSAGE(!KilledBy(kShooter, shot, &dead, &theirs, nullptr, nullptr), "[pvp-kill-attacker] another finished it");
    // Alive: not a kill.
    PW::PlayerCombat alive;
    CHECK_MESSAGE(!KilledBy(kShooter, shot, &alive, &mine, nullptr, nullptr), "[pvp-kill-alive]");
    // Died at a later tick (a fall after the hit): not this shot's kill.
    const PW::PlayerCombat later = Died(kTick + 5);
    CHECK_MESSAGE(!KilledBy(kShooter, shot, &later, &mine, nullptr, nullptr), "[pvp-kill-life-tick] died later");
    // The hit record of another tick (the shooter's hit was an earlier one).
    const PW::HitLog earlier = HitBy(kShooter, kTick - 30);
    CHECK(!KilledBy(kShooter, shot, &dead, &earlier, nullptr, nullptr));
    // The shooter's hit of that tick, then another's in the same step: the last one is the death's.
    PW::HitLog after = mine;
    after.hits.push_back(PW::Hit{kTick, 9, kOtherPart});
    CHECK_MESSAGE(!KilledBy(kShooter, shot, &dead, &after, nullptr, nullptr), "[pvp-kill-last-hit] the last hit is the death's");
    // No hit in this life.
    const PW::HitLog none;
    CHECK(!KilledBy(kShooter, shot, &dead, &none, nullptr, nullptr));
    // Its states not received yet: not (yet) a kill.
    CHECK(!KilledBy(kShooter, shot, nullptr, nullptr, nullptr, nullptr));
    // The shot's kind says where to look: a player's death does not make a World shot a kill.
    CHECK_MESSAGE(!KilledBy(kShooter, ShotAt(kVictim, sim::ShotHitKind::World), &dead, &mine, nullptr, nullptr), "[pvp-kill-by-kind]");
    // A miss names no one.
    CHECK_MESSAGE(!KilledBy(kShooter, ShotAt(0, sim::ShotHitKind::Miss), &dead, &mine, nullptr, nullptr), "[pvp-kill-miss]");
}

TEST_CASE("client: hit marks: a target that broke at the shot's tick is a kill; one broken before is not") {
    const PW::ShotRecord shot = ShotAt(kVictim, sim::ShotHitKind::World);
    PW::TargetState broke;
    broke.brokenTick = kTick;
    CHECK_MESSAGE(KilledBy(kShooter, shot, nullptr, nullptr, &broke, nullptr), "[pvp-kill-target]");
    PW::TargetState before;
    before.brokenTick = kTick - 10;
    CHECK_MESSAGE(!KilledBy(kShooter, shot, nullptr, nullptr, &before, nullptr), "[pvp-kill-target-tick] broken before");
    PW::TargetState whole;
    whole.hp = 50'000;
    CHECK(!KilledBy(kShooter, shot, nullptr, nullptr, &whole, nullptr));
    // A wall (no target named): not.
    CHECK(!KilledBy(kShooter, ShotAt(0, sim::ShotHitKind::World), nullptr, nullptr, &broke, nullptr));
}

TEST_CASE("client: hit marks: a monster that died at the shot's tick by the shooter's shot is the shooter's kill") {
    const PW::ShotRecord shot = ShotAt(kVictim, sim::ShotHitKind::Body);
    const PW::MonsterHealth dead{.hp = 0, .deathTick = kTick, .killer = kShooter};
    CHECK_MESSAGE(KilledBy(kShooter, shot, nullptr, nullptr, nullptr, &dead), "[mb-kill-monster]");
    const PW::MonsterHealth theirs{.hp = 0, .deathTick = kTick, .killer = 9};
    CHECK_MESSAGE(!KilledBy(kShooter, shot, nullptr, nullptr, nullptr, &theirs), "[mb-kill-monster-killer] another finished it");
    const PW::MonsterHealth later{.hp = 0, .deathTick = kTick + 5, .killer = kShooter};
    CHECK_MESSAGE(!KilledBy(kShooter, shot, nullptr, nullptr, nullptr, &later), "[mb-kill-monster-tick] died of a later shot");
    const PW::MonsterHealth alive{.hp = 1};
    CHECK_MESSAGE(!KilledBy(kShooter, shot, nullptr, nullptr, nullptr, &alive), "[mb-kill-monster-alive]");
}
