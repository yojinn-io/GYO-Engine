#pragma once

// A monster's blows (monster-brain declaration 5.5): its brain begins one of its kind's attacks (ThinkMonsters: ReadyAttacks, BeginAttack), it stands
// turned as it was through the windup, and then strikes every living player it reaches. One with landings (sim::AttackShape)
// chooses them as it begins (pvp-boss declaration 5.2).
//
//   FixedUpdate/PostUpdate  StrikePlayers   the authority, after JudgeShots: one shot dead in the step strikes nobody
//
// What it does is replicated (MonsterAct), so a Client tells the windup.

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/base/Result.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/physics_3d/Physics3dError.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// The last attack a monster began: its place in its kind's attacks, when (0: none yet), and where it goes. Written once an
// attack: how far it has come is told by the tick. Decision data, never rolled back, replicated.
struct MonsterAct final {
    std::uint8_t attack = 0;
    std::uint64_t since = 0;
    // How many of at are its landings (sim::LandingFor); the rest are zero.
    std::uint8_t landings = 0;
    std::array<Math::Vec3, sim::kMaxLandings> at{};
    [[nodiscard]] std::span<const Math::Vec3> Landings() const { return std::span(at).first(landings); }
    friend bool operator==(const MonsterAct& a, const MonsterAct& b) noexcept {
        const auto same = [](const Math::Vec3& one, const Math::Vec3& other) { return one.x == other.x && one.y == other.y && one.z == other.z; };
        return a.attack == b.attack && a.since == b.since && std::ranges::equal(a.Landings(), b.Landings(), same);
    }
};
void HashValue(K::Hasher& h, const MonsterAct& v);

// Where an attack is at a tick.
enum class AttackPhase : std::uint8_t { None, Windup, Strike, Recovery };
// None: it has begun none, the last is over, or its kind has none of that number (a Client that meets it before it leaves a
// Match of other content).
[[nodiscard]] AttackPhase PhaseOf(const character::CharacterDefinition& kind, const MonsterAct& act, std::uint64_t tick, std::uint64_t stepNanoseconds);

// The bodies a blow meets.
[[nodiscard]] sim::UprightBody UprightOf(const character::CharacterDefinition& kind, const MonsterBody& body);
[[nodiscard]] sim::UprightBody UprightOf(const character::CharacterDefinition& kind, const PlayerBody& body);

// A monster as its attacks go out from it.
struct Attacker final {
    const character::CharacterDefinition& kind;
    const MonsterBody& body;
};
// A living player it sees, and those its attacks may be aimed at.
struct Prey final {
    K::EntityId id = 0;
    sim::UprightBody body{};
};
struct Quarry final {
    // Whom it is after (nullopt: it does not see it).
    std::optional<Prey> target{};
    // All it sees, by ascending id. Asked only of a kind that aims at them (sim::AttackAim::Turns).
    std::vector<Prey> seen{};
};

// The attacks that may begin now, by name: past their cooldown, and somebody is where they go, behind no wall. An arc goes
// where the target is within it and at a height it is at too, however far: a brain asks that apart (target_within). One
// with landings needs somebody within its reach, to have one. ready: from which tick each of its kind's attacks may begin
// again (MonsterBrain::attackReady).
[[nodiscard]] GYO::Engine::Base::Result<std::vector<std::string_view>, GYO::Engine::Physics3d::Physics3dError> ReadyAttacks(
    const Walls& walls, const Attacker& attacker, const std::vector<std::uint64_t>& ready, const Quarry& quarry, std::uint64_t now);

// What a monster keeps from one attack to the next (MonsterBrain).
struct AttackMemory final {
    std::vector<std::uint64_t>& ready;
    // Whom the last landing by turns went to (0: nobody yet).
    K::EntityId& lastAimed;
};
// Begins the attack of a name, unless it may not begin again yet, or it goes to landings and there is nobody to aim at:
// then the monster stands and waits.
[[nodiscard]] GYO::Engine::Base::Result<void, GYO::Engine::Physics3d::Physics3dError> BeginAttack(
    const Walls& walls, const GameRules& rules, const Attacker& attacker, std::string_view name, const Quarry& quarry, std::uint64_t now,
    std::uint64_t stepNanoseconds, const AttackMemory& memory, K::Mut<MonsterAct>& act);

struct StrikePlayersSystem final {
    static constexpr std::string_view kName = "StrikePlayers";
};

// The component, what is replicated of it and the System, in every World. Called after RegisterMonsters.
void RegisterMonsterStrikes(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
