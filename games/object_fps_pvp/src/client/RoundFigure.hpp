#pragma once

// The figure on the round's page (pvp-result-page declaration 2.4): the player's character, standing with empty hands,
// before a camera of its own that draws nothing else. gyo.ui draws no model, so the page leaves its middle empty and
// lies over this camera's picture; the cameras at the eye are off meanwhile, and the game is not seen.
//
//   GamePage.Enter.Round  EnterRoundFigure
//   GamePage.Exit.Round   ExitRoundFigure

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

namespace object_fps_pvp::client {

void BuildRoundFigure(GYO::Engine::Orchestration::WorldSetup& setup);
// The figure's camera, off.
void PrepareRoundFigure(GYO::Kernel::World& world);

} // namespace object_fps_pvp::client
