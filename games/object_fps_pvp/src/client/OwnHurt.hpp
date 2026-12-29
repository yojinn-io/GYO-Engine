#pragma once

// Whether the own player was hurt, for what being hurt puts an end to (pvp-hurt-closes-inventory declaration 2: the
// inventory page). Judged in one place, so that everything it ends is ended by the same thing.

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

namespace object_fps_pvp::client {

// Frame World. Hurt is being struck and losing HP by it (PlayerCombat::hurtTick), or no longer living: dead, whatever it
// died of, or gone from the match. Bleeding is none: it would end them again and again. A landing is in no HitLog, and a
// hit that took nothing is in it, so neither the log nor the HP tells.
struct OwnHurt final {
    static constexpr bool kInSummary = false;
    // Since the last frame: true for that frame alone.
    bool now = false;
};

// The game screen: the resource and its System (Main/PreUpdate: before the pages' Systems, which read it).
void BuildOwnHurt(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
