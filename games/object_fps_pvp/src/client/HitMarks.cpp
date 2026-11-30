#include "object_fps_pvp/client/HitMarks.hpp"

namespace object_fps_pvp::client {

bool KilledBy(const GYO::Kernel::EntityId shooter, const world::ShotRecord& shot, const world::PlayerCombat* victim,
              const world::HitRecord* victimHits, const world::TargetState* target) noexcept {
    if (shot.target == 0) return false;
    switch (shot.kind) {
    case sim::ShotHitKind::Player:
        return victim != nullptr && victimHits != nullptr && victim->life == sim::LifeState::Dead && victim->lifeTick == shot.tick &&
               victimHits->tick == shot.tick && victimHits->attacker == shooter;
    case sim::ShotHitKind::World:
        return target != nullptr && target->brokenTick != 0 && target->brokenTick == shot.tick;
    case sim::ShotHitKind::Miss:
        break;
    }
    return false;
}

} // namespace object_fps_pvp::client
