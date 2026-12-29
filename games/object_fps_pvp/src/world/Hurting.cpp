#include "world/Hurting.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"

#include "engine/base/Assert.hpp"

#include <cstddef>

namespace object_fps_pvp::world {

namespace N = GYO::Engine::Net;

void Die(PlayerCombat& combat, const std::optional<Wielded>& wielded, WeaponTimings& timings, const sim::DeathRules& death, const std::uint64_t now,
         const std::uint64_t stepNanos) {
    combat.life = sim::LifeState::Dead;
    combat.lifeTick = now;
    combat.respawnTick = now + sim::TicksFor(death.afterSeconds, stepNanos);
    if (wielded) StopReload(timings, wielded->state);
}

sim::Hurting HurtPart(PartHealths& partHealths, const K::EntityId target, const sim::HitPart struck, const sim::BodyPart& part, const std::uint32_t hp,
                      const std::uint32_t amount) {
    const std::size_t own = sim::IndexOf(struck);
    auto partHealth = partHealths.GetMut<PartHealth>(target);
    GYO_ASSERT((!part.maximumHp || partHealth) && "a character with a part of its own HP is spawned with PartHealth");
    const sim::HitPoints before{hp, part.maximumHp ? partHealth.Read().hp[own] : 0};
    const sim::Hurting hurt = sim::Hurt(before, &part, amount);
    if (hurt.left.partHp != before.partHp) partHealth->hp[own] = hurt.left.partHp;
    return hurt;
}

std::uint32_t TakeHit(Harm& harm, const GameRules& rules, HurtPlayer player, const Hit& hit, const sim::BodyPart& part, const std::uint32_t amount,
                      const std::uint64_t stepNanos) {
    const sim::Hurting hurt = HurtPart(harm.partHealths, player.id, hit.part, part, player.combat.Read().hp, amount);
    StruckTo(player.combat.Get(), hurt.left.hp, hit.tick);
    (void)N::ApplyDiff(player.hits, harm.hitHistories.GetMut<N::DiffHistory<HitLog>>(player.id), HitLog::Diff{HitLog::Diff::Op::Add, hit});
    if (hurt.left.hp == 0) {
        Die(player.combat.Get(), harm.weapons.Of(rules, player.id), harm.weapons.timings, rules.tables.death, hit.tick, stepNanos);
    }
    return hurt.damage;
}

} // namespace object_fps_pvp::world
