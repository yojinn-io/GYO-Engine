#pragma once

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Targets.hpp"

#include "engine/kernel/Kernel.hpp"

namespace object_fps_pvp::client {

// Whether the shooter's judged shot killed what it hit, from what the Match judged and sent (the Client judges no
// shot), by the shot's kind: a player hit that died at the shot's tick by the shooter's hit (the last hit of its
// HitLog is of that tick and names the shooter: of two shots on one player in one step only the one that took its
// last health is its death's), a monster that died at the shot's tick by the shooter's (it keeps its
// killer), or a Shootable met (a target) that broke at the shot's tick. A state not received yet:
// not a kill.
[[nodiscard]] bool KilledBy(GYO::Kernel::EntityId shooter, const world::ShotRecord& shot, const world::PlayerCombat* victim,
                            const world::HitLog* victimHits, const world::TargetState* target,
                            const world::MonsterHealth* monster) noexcept;

} // namespace object_fps_pvp::client
