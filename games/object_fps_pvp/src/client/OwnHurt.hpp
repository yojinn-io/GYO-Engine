#pragma once

// Whether the own player was hurt, for what being hurt puts an end to (pvp-hurt-closes-inventory declaration 2: the
// inventory page). Judged in one place, so that everything it ends is ended by the same thing.

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>

namespace object_fps_pvp::client {

// Frame World. Hurt is HP lost, whatever took it: a landing is in no HitLog, and a hit that took nothing is in it.
struct OwnHurt final {
    static constexpr bool kInSummary = false;
    // Less HP in this frame than in the last one: true for that frame alone.
    bool now = false;
    // As last seen (none seen yet, or gone: 0, below which nothing falls: the player's first sight is no hurt).
    std::uint32_t hp = 0;
};

// The game screen: the resource and its System (Main/PreUpdate: before the pages' Systems, which read it).
void BuildOwnHurt(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
