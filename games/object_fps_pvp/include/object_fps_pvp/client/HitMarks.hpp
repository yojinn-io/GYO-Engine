#pragma once

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Targets.hpp"

#include "engine/kernel/Kernel.hpp"

namespace object_fps_pvp::client {

// Whether the shooter's judged shot killed what it hit, from what the Match judged and sent (the Client judges no
// shot): a player that died at the shot's tick by the shooter's hit (its HitRecord of that tick names the shooter: of
// two shots on one player in one step only the one that took its last health is its death's), or a target that broke
// at the shot's tick. The target's state may be absent (not received yet, not that kind): not a kill.
[[nodiscard]] bool KilledBy(GYO::Kernel::EntityId shooter, const world::ShotRecord& shot, const world::PlayerCombat* victim,
                            const world::HitRecord* victimHits, const world::TargetState* target) noexcept;

} // namespace object_fps_pvp::client
