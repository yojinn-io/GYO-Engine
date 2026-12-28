// Which of the HUD's blocks show (client/HudView.hpp, DecideHud), a cell of the design's two tables each: by the page
// open and by what the player is doing. What the running Client draws of it is in ClientTests.cpp ("client: hud: ...").
#include <doctest/doctest.h>

#include "client/HudView.hpp"

#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::client;

namespace {

// The game played: loaded, connected, alive, on a leg with a limit.
HudMoment Playing() { return {.covered = true, .connected = true, .there = true, .alive = true, .timed = true}; }

// The blocks that show, a letter each: Time, Health, Weapons, crossHair (X), hit Marker, hUrt, Card, Names, Skip; then
// the status's number.
std::string Blocks(const HudMoment& moment) {
    const HudShown shown = DecideHud(moment);
    std::string out;
    for (const auto& [on, letter] : std::vector<std::pair<bool, char>>{{shown.time, 'T'}, {shown.health, 'H'}, {shown.weapons, 'W'}, {shown.crosshair, 'X'},
                                                                      {shown.hitMarker, 'M'}, {shown.hurt, 'U'}, {shown.card, 'C'}, {shown.names, 'N'},
                                                                      {shown.skip, 'S'}}) {
        if (on) out += letter;
    }
    if (shown.status != HudStatus::None) out += std::to_string(static_cast<int>(shown.status));
    return out;
}

} // namespace

TEST_CASE("client: hud: each page leaves of it what the design says") {
    for (const auto& [page, blocks] : std::vector<std::pair<GamePage, std::string>>{
             {GamePage::Loading, "THWXMUCN"}, {GamePage::Playing, "THWXMUCN"}, {GamePage::Console, "THWXMUCN"},
             {GamePage::Paused, "HWUN"},      {GamePage::Leaving, "THWUN"},    {GamePage::Talk, "THWUN"},
             {GamePage::Shop, "THWUN"},       {GamePage::Settings, ""},        {GamePage::Inventory, ""},
             {GamePage::Stash, ""},           {GamePage::Round, ""},           {GamePage::Waiting, ""},
             {GamePage::WaitingLeave, ""}}) {
        CAPTURE(static_cast<int>(page));
        HudMoment moment = Playing();
        moment.page = page;
        CHECK_MESSAGE(Blocks(moment) == blocks, "[pvp-hud-page] " << Blocks(moment));
        CHECK_MESSAGE(DecideHud(moment).shapes == !blocks.empty(), "[pvp-hud-page-shapes]");
    }
}

TEST_CASE("client: hud: what the player is doing leaves of it what the design says") {
    const auto with = [](const auto& change) {
        HudMoment moment = Playing();
        change(moment);
        return Blocks(moment);
    };
    CHECK_MESSAGE(with([](HudMoment& m) { m.covered = false; }).empty(), "[pvp-hud-covered] nothing before the loading screen covers the game");
    CHECK_MESSAGE(with([](HudMoment& m) { m.timed = false; }) == "HWXMUCN", "[pvp-hud-no-limit]");
    // The cutscene: its skip alone, once it is offered.
    CHECK_MESSAGE(with([](HudMoment& m) { m.cutscene = true; }).empty(), "[pvp-hud-cutscene]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.cutscene = m.skipOffered = true; }) == "S", "[pvp-hud-cutscene]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.skipOffered = true; }) == "THWXMUCN", "[pvp-hud-cutscene] no skip without one");
    // Not in the game: why, alone.
    CHECK_MESSAGE(with([](HudMoment& m) { m.mismatch = true; }) == "1", "[pvp-hud-status-alone] the content is not the Match's");
    CHECK_MESSAGE(with([](HudMoment& m) { m.connected = false; }) == "2", "[pvp-hud-status-alone] connecting, though the player is still shown");
    CHECK_MESSAGE(with([](HudMoment& m) { m.there = m.alive = false; }) == "3", "[pvp-hud-status-alone] joining");
    CHECK_MESSAGE(with([](HudMoment& m) { m.there = m.alive = false; m.settled = true; }).empty(), "[pvp-hud-status-alone] settled: the Waiting page says it");
    // Dead: that, and the time.
    CHECK_MESSAGE(with([](HudMoment& m) { m.alive = false; m.respawns = true; }) == "T4", "[pvp-hud-dead]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.alive = false; }) == "T5", "[pvp-hud-dead]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.alive = false; m.page = GamePage::Paused; }) == "5", "[pvp-hud-dead] the pause says the time itself");
}
