#pragma once

// Whether the own player was hurt, for what being hurt puts an end to (pvp-hurt-closes-inventory declaration 2: the
// inventory page). Judged in one place, so that everything it ends is ended by the same thing.

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

namespace object_fps_pvp::client {

// Frame World. Hurt is HP lost, whatever took it: a landing is in no HitLog, and a hit that took nothing is in it. Death
// (all of it lost) is one too.
struct OwnHurt final {
    static constexpr bool kInSummary = false;
    // Less HP in this frame than in the last one: true for that frame alone.
    bool now = false;
};

// The game screen: the resource and its System (Main/PreUpdate: before the pages' Systems, which read it).
void BuildOwnHurt(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
