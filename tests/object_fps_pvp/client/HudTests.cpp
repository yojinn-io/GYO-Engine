// Which of the HUD's blocks show (client/HudView.hpp, DecideHud), a cell of the design's two tables each: by the page
// open and by what the player is doing. What the running Client draws of it is in ClientTests.cpp ("client: hud: ...").
#include <doctest/doctest.h>

#include "client/HudView.hpp"
#include "object_fps_pvp/present/Hud.hpp"

#include "engine/ui/UiDocumentCodec.hpp"

#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::client;

namespace {

// The game played: loaded, connected, alive, on a leg with a limit.
HudMoment Playing() { return {.covered = true, .connected = true, .there = true, .alive = true, .timed = true}; }

// The blocks that show, a letter each: Time, Health, Weapons, crossHair (X), hit Marker, hUrt, Card, Names, Skip; then
// the status's name.
std::string Blocks(const HudMoment& moment) {
    const HudShown shown = DecideHud(moment);
    std::string out;
    for (const auto& [on, letter] : std::vector<std::pair<bool, char>>{{shown.time, 'T'}, {shown.health, 'H'}, {shown.weapons, 'W'}, {shown.crosshair, 'X'},
                                                                      {shown.hitMarker, 'M'}, {shown.hurt, 'U'}, {shown.card, 'C'}, {shown.names, 'N'},
                                                                      {shown.skip, 'S'}}) {
        if (on) out += letter;
    }
    switch (shown.status) {
    case HudStatus::None: break;
    case HudStatus::Mismatch: out += " mismatch"; break;
    case HudStatus::Connecting: out += " connecting"; break;
    case HudStatus::Joining: out += " joining"; break;
    case HudStatus::Respawn: out += " respawn"; break;
    case HudStatus::Over: out += " over"; break;
    }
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
    CHECK_MESSAGE(with([](HudMoment& m) { m.cutscene = m.skipOffered = true; m.page = GamePage::Settings; }).empty(), "[pvp-hud-cutscene] a page that hides the HUD hides its skip");
    for (const GamePage page : {GamePage::Paused, GamePage::Leaving}) {
        CHECK_MESSAGE(with([page](HudMoment& m) { m.cutscene = m.skipOffered = true; m.page = page; }).empty(), "[pvp-hud-cutscene-paused] the key skips nothing there");
    }
    // The connection ended: nothing, not that it connects (the leave's confirmation may stay open over the game).
    CHECK_MESSAGE(with([](HudMoment& m) { m.connected = false; m.ended = true; }).empty(), "[pvp-hud-ended]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.connected = false; m.ended = true; m.page = GamePage::Leaving; }).empty(), "[pvp-hud-ended]");
    // Not in the game: why, alone.
    CHECK_MESSAGE(with([](HudMoment& m) { m.mismatch = true; }) == " mismatch", "[pvp-hud-status-alone] the content is not the Match's");
    CHECK_MESSAGE(with([](HudMoment& m) { m.connected = false; }) == " connecting", "[pvp-hud-status-alone] connecting, though the player is still shown");
    CHECK_MESSAGE(with([](HudMoment& m) { m.there = m.alive = false; }) == " joining", "[pvp-hud-status-alone] joining");
    CHECK_MESSAGE(with([](HudMoment& m) { m.there = m.alive = false; m.settled = true; }).empty(), "[pvp-hud-status-alone] settled: the Waiting page says it");
    // Dead: that, and the time.
    CHECK_MESSAGE(with([](HudMoment& m) { m.alive = false; m.respawns = true; }) == "T respawn", "[pvp-hud-dead]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.alive = false; }) == "T over", "[pvp-hud-dead]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.alive = false; m.page = GamePage::Paused; }) == " over", "[pvp-hud-dead] the pause says the time itself");
}

// Two files have the weapons' corner between them: a row's height is written in pixels in hud.json and is a share of the
// corner in pvp_hud.json; they agree when the two rows are the corner's height.
TEST_CASE("client: hud: the weapons' two rows are as high together as their corner in the document") {
    namespace Ui = GYO::Engine::Ui;
    const auto shipped = [](const char* name) {
        std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/ui/" + name, std::ios::binary);
        REQUIRE(file);
        std::stringstream text;
        text << file.rdbuf();
        return text.str();
    };
    std::string error;
    const auto settings = object_fps_pvp::present::ParseHudSettings(shipped("hud.json"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    const auto document = Ui::UiDocumentCodec::Parse(shipped("pvp_hud.json"));
    REQUIRE(document.has_value());
    const Ui::UiElement* corner = nullptr;
    const auto find = [&](const auto& self, const std::vector<Ui::UiElement>& elements) -> void {
        for (const Ui::UiElement& element : elements) {
            if (element.id == "weapons_corner") corner = &element;
            self(self, element.children);
        }
    };
    for (const Ui::UiCanvas& canvas : document->canvases) find(find, canvas.children);
    REQUIRE(corner != nullptr);
    CHECK_MESSAGE(settings->weapons->heldRow + settings->weapons->otherRow == doctest::Approx(corner->rect.sizeDelta.y), "[pvp-hud-weapon-rows]");
}
