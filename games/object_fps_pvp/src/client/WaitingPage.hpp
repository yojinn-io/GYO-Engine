#pragma once

// The page of a player whose round is settled while the others' are not, on a leg the team leaves together (sim::AfterExtractRules;
// pvp-extraction-loop declaration 2.5; GamePage::Waiting, canvas "waiting" of assets/object_fps_pvp/ui/pvp_game.json): how
// the round ended, how many are waited for, and the way back to the lobby, confirmed once on a page of its own
// (GamePage::WaitingLeave, canvas "leave"; the save is written, nothing is lost). One joined again waits on the loading
// screen, with no picture of the game to come; its 中止 is confirmed on the same page (GameEnd.cpp, Evacuate).
// The game is seen behind it from where the player last was. It goes with the game's World, once the Match moves on.
//
//   GamePage.Enter.Waiting       EnterWaiting
//   GamePage.Enter.WaitingLeave  EnterWaitingLeave
//   Main/Update             OpenWaiting   on the pages of a game that shows
//                           LeaveTheWait  pvp.wait_leave asks; pvp.leave_cancel waits on, pvp.leave goes to the lobby
//                           ShowTeamWait  on the page

#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/UiLines.hpp"

#include "engine/orchestration/Orchestration.hpp"

#include <string>

namespace object_fps_pvp::client {

// Who is waited for, in the player's words (team.wait; empty: the file does not write it).
[[nodiscard]] std::string TeamWaitText(const present::UiLines& lines, const ClientView::TeamWait& wait);

void BuildWaitingPage(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
