#pragma once

// The box a player's round ends with (a single player's, and a team's that goes on together; pvp-extraction-loop declaration 2.6; GamePage::Round, canvas "round" of
// assets/object_fps_pvp/ui/pvp_game.json): how it ended, what was taken out, the deaths and whether the save was written,
// shown once the game the player came back to is ready; a list longer than a page is turned with ▲ and ▼; 閉じる and Esc go
// on to that game.
//
//   GamePage.Enter.Round  EnterRound
//   Main/Update           RoundActions  on the page
//                         OpenRound     while playing: a round whose settlement came after the game was back

#include "object_fps_pvp/client/Screens.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

// The round the player came back from (a Resource of the game screen's Frame World; ScreenChange::round), until its box
// was shown; then the lines of the box's list, how many a page shows and the page it is on.
struct ReturnedRound final {
    static constexpr bool kInSummary = false;
    std::optional<RoundSummary> round;
    std::vector<std::string> lines{};
    std::size_t pageRows = 1;
    std::size_t page = 0;
};

void BuildRoundPage(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
