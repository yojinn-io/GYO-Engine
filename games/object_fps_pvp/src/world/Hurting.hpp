#pragma once

// The one way a character is hurt in a step, whatever hurts it (a player's shot: JudgeShots; a monster's blow:
// StrikePlayers; its bolt: FlyThings): what the damage takes off its HP and off the struck part's own, and for a player its hit on record and
// its death.

#include "object_fps_pvp/sim/MeleeAttack.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "world/Wielding.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/net/Replication.hpp"

#include <cstdint>
#include <optional>

namespace object_fps_pvp::world {

using PartHealths = K::Query<K::Write<PartHealth>>;
using WeaponTimings = K::Query<K::Write<WeaponTiming>>;

// The weapons in the players' hands.
struct WeaponsInHand final {
    using ParamFields = K::TypeList<ActiveQuery, HeldQuery, ItemQuery, WeaponTimings>;
    ActiveQuery active;
    HeldQuery held;
    ItemQuery items;
    WeaponTimings timings;
    [[nodiscard]] std::optional<Wielded> Of(const GameRules& rules, const K::EntityId player) {
        return WieldedBy(rules, active, held, items, player);
    }
};

// What a hurt writes besides the HP.
struct Harm final {
    using HitHistories = K::Query<K::Write<GYO::Engine::Net::DiffHistory<HitLog>>>;
    using ParamFields = K::TypeList<PartHealths, HitHistories, WeaponsInHand>;
    PartHealths partHealths;
    HitHistories hitHistories;
    WeaponsInHand weapons;
};

// A living player dies at this tick: what follows (a respawn, or its round's end) waits the death rules' time, and a reload
// in progress of the weapon it holds (wielded) is dropped.
void Die(PlayerCombat& combat, const std::optional<Wielded>& wielded, WeaponTimings& timings, const sim::DeathRules& death, std::uint64_t now,
         std::uint64_t stepNanos);

// amount of damage takes from a character with hp left where it struck: from the struck part's own HP here, from the
// character's own by the caller, whose component that is. part: the struck part's row (FinalBodyPart).
[[nodiscard]] sim::Hurting HurtPart(PartHealths& partHealths, K::EntityId target, sim::HitPart struck, const sim::BodyPart& part, std::uint32_t hp,
                                    std::uint32_t amount);

// A living player and what a hurt writes of it.
struct HurtPlayer final {
    K::EntityId id = 0;
    K::Mut<PlayerCombat> combat;
    K::Mut<HitLog> hits;
};
// A living player takes a hit (part: the row of hit.part) of amount: its HP, the hit on its record, and its death when
// nothing is left. The damage recorded.
std::uint32_t TakeHit(Harm& harm, const GameRules& rules, HurtPlayer player, const Hit& hit, const sim::BodyPart& part, std::uint32_t amount,
                      std::uint64_t stepNanos);

// Whom a monster's attack may strike. (A player SeatPlayers has not seated, without a PlayerMotion, is not in the match.)
using Struck = K::Query<K::Read<PlayerBody>, K::Read<CharacterKindId>, K::Write<PlayerCombat>, K::Write<HitLog>, K::Write<BodyEffects>,
                        K::With<PlayerMotion>>;
// A living player takes an attack of a monster (striker): its damage, on the first part of its kind (an animation of a hit
// needs one), and, if that leaves it alive, the effects the attack gives.
void TakeAttack(Harm& harm, const GameRules& rules, Struck& players, K::EntityId player, K::EntityId striker, const sim::MeleeAttack& attack,
                std::uint64_t now, std::uint64_t stepNanos);

} // namespace object_fps_pvp::world
