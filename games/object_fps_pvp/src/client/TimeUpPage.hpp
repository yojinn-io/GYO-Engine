#pragma once

// The time limit reached under a sky that has something to show for it (present::SkyAfterLimit; v8-product-pvp-black-hole-sky
// declaration 12): the game's picture stays that long before what comes next (GamePage::TimeUp). It goes by the limit
// alone, whatever the round's result, and by this Client's own time: the Match knows nothing of it, the save is written as
// the settlement comes, and only the change of the screen waits (ScreenRequest::held). The player may look round and
// nothing else: no HUD, no weapon, no way out; a single player's game is held.
//
//   Main/PreUpdate        FollowTimeUp   sees the limit, holds the screen, asks for the page; lets go when it is over
//   GamePage.Enter.TimeUp                the pointer asked back, whatever page the limit came on; the weapon goes ...
//   GamePage.Exit.TimeUp                 ... and is back
//
// Not for one who does not see the arena at that moment (the loading screen), has set off, or leaves the game already.

#include "object_fps_pvp/client/ClientWorld.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <optional>

namespace object_fps_pvp::client {

// A Resource of every Frame World; a new leg begins with a new one, so it comes once a round.
struct TimeUp final {
    static constexpr bool kInSummary = false;
    // RealTime when the limit was seen.
    std::optional<GYO::Engine::WorldTime::Nanoseconds> since;
    // How much of the sky's seconds has gone; it stays 1.
    float gone = 0.0F;
};

void RegisterTimeUpTypes(GYO::Engine::Orchestration::WorldSetup& setup);
void BuildTimeUpPage(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
