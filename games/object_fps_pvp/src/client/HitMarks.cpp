#include "object_fps_pvp/client/HitMarks.hpp"

namespace object_fps_pvp::client {

bool KilledBy(const GYO::Kernel::EntityId shooter, const world::ShotRecord& shot, const world::PlayerCombat* victim,
              const world::HitLog* victimHits, const world::TargetState* target, const world::MonsterHealth* monster) noexcept {
    if (shot.target == 0) return false;
    switch (shot.kind) {
    case sim::ShotHitKind::Body:
    {
        if (monster != nullptr) return monster->deathTick != 0 && monster->deathTick == shot.tick && monster->killer == shooter;
        const world::Hit* last = victimHits != nullptr ? victimHits->Last() : nullptr;
        return victim != nullptr && last != nullptr && victim->life == sim::LifeState::Dead && victim->lifeTick == shot.tick &&
               last->tick == shot.tick && last->attacker == shooter;
    }
    case sim::ShotHitKind::World:
        return target != nullptr && target->brokenTick != 0 && target->brokenTick == shot.tick;
    case sim::ShotHitKind::Miss:
        break;
    }
    return false;
}

} // namespace object_fps_pvp::client
