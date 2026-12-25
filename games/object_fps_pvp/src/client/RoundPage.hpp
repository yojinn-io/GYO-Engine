#pragma once

// The page a round ends with (pvp-result-page declaration; GamePage::Round, canvas "round" of
// assets/object_fps_pvp/ui/pvp_result.json): how it ended, how long it was played, whom it killed, what was taken out or
// lost and whether the save was written, with the player's figure (client/RoundFigure.hpp), shown once the game the
// player came back to is ready; a list longer than a page is turned with ▲ and ▼; 閉じる and Esc go on to that game.
//
//   GamePage.Enter.Round  EnterRound
//   Main/Update           RoundActions  on the page

#include "object_fps_pvp/client/Screens.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/ui/UiAsset.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

// The round the player came back from (a Resource of the game screen's Frame World; ScreenChange::round), until its page
// was shown, that page's document (none without a round) and the player's name (ClientStart::name; empty: none); then what the page lists, how many rows a page of it shows
// and the page it is on.
struct ReturnedRound final {
    static constexpr bool kInSummary = false;
    std::optional<RoundSummary> round;
    GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset> document{};
    std::string player{};
    std::vector<RoundItem> items{};
    std::size_t pageRows = 1;
    std::size_t page = 0;
};

void BuildRoundPage(O::WorldSetup& setup);
void PrepareRoundPage(GYO::Kernel::World& world, std::optional<RoundSummary> round, std::string player);

} // namespace object_fps_pvp::client
