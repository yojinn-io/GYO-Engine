#pragma once

// A monster's blows (monster-brain declaration 5.5): its brain begins one of its kind's attacks (ThinkMonsters: ReadyAttacks, BeginAttack), it stands
// turned as it was through the windup, and then strikes every living player it reaches.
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

#include <cstdint>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// The last attack a monster began: its place in its kind's attacks, and when (0: none yet). Written once an attack: how far
// it has come is told by the tick. Decision data, never rolled back, replicated.
struct MonsterAct final {
    std::uint8_t attack = 0;
    std::uint64_t since = 0;
    friend bool operator==(const MonsterAct&, const MonsterAct&) = default;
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

// The attacks that may begin now and go where a body is, by name: past their cooldown, the body within their arc, at a
// height they are at too and behind no wall. However far it is: a brain asks that apart (target_within). ready: from which
// tick each of its kind's attacks may begin again (MonsterBrain::attackReady).
[[nodiscard]] GYO::Engine::Base::Result<std::vector<std::string_view>, GYO::Engine::Physics3d::Physics3dError> ReadyAttacks(
    const Walls& walls, const character::CharacterDefinition& kind, const std::vector<std::uint64_t>& ready, const MonsterBody& body,
    const sim::UprightBody& target, std::uint64_t now);

// Begins the attack of a name, unless it may not begin again yet: then the monster stands and waits.
void BeginAttack(const character::CharacterDefinition& kind, std::string_view name, std::uint64_t now, std::uint64_t stepNanoseconds,
                 std::vector<std::uint64_t>& ready, K::Mut<MonsterAct>& act);

struct StrikePlayersSystem final {
    static constexpr std::string_view kName = "StrikePlayers";
};

// The component, what is replicated of it and the System, in every World. Called after RegisterMonsters.
void RegisterMonsterStrikes(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
