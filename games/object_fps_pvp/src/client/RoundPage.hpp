#pragma once

// The box a single player's round ends with (pvp-extraction-loop declaration 2.6; GamePage::Round, canvas "round" of
// assets/object_fps_pvp/ui/pvp_game.json): how it ended, what was taken out, the deaths and whether the save was written,
// shown once the game the player came back to is ready; 閉じる and Esc go on to that game.
//
//   GamePage.Enter.Round  EnterRound
//   Main/Update           CloseRound   on the page

#include "object_fps_pvp/client/Screens.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <optional>

namespace object_fps_pvp::client {

// The round the player came back from (a Resource of the game screen's Frame World; ScreenChange::round), until its box
// was shown.
struct ReturnedRound final {
    static constexpr bool kInSummary = false;
    std::optional<RoundSummary> round;
};

void BuildRoundPage(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
