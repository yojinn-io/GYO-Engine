#pragma once

// The characters standing on a menu-like screen (the main menu, the rooms): the players' own model, idle, empty handed,
// between the screen's backdrop and its page. Three cameras on the window, in their order:
//
//   kBackdropCamera  2D, clears; the backdrop's document (pvp_backdrop.json)
//   kFigureCamera    3D, clears nothing; the figures
//   kScreenCamera    2D, clears nothing; the screen's pages (ScreenBuilds.hpp)
//
// so a page with a backdrop of its own (the loading, the settings) covers the figures, and one without shows them.
//
//   Main/Update  FitFigureCamera   keeps the figures where the page's elements are, whatever the window's shape
//                StandFigures      a body for each place, posed; none for a place gone

#include "object_fps_pvp/character/CharacterDefinition.hpp"

#include "engine/orchestration/Orchestration.hpp"

#include <optional>
#include <vector>

namespace object_fps_pvp::client {

// Where a figure stands, in the units of the pages' layout (gyo.ui's design canvas, 1920 x 1080 expanded), from the
// middle of the window: +x right, +y down as in the documents. feet: the soles; height: from them to the top of the head.
struct FigurePlace final {
    float x = 0.0F;
    float feet = 0.0F;
    float height = 0.0F;
    friend bool operator==(const FigurePlace&, const FigurePlace&) = default;
};

// The screen's places, each taken or not; a screen writes it as its players come and go. A figure is its place's (the index):
// one that comes or goes leaves the others as they stand.
struct ScreenFigures final {
    static constexpr bool kInSummary = false;
    std::vector<std::optional<FigurePlace>> places;
};

// The screen's figures: its cameras, its backdrop and the first places. After the screen's document is placed
// (PlaceScreenCamera: its camera is made the last of the three). player: the players' kind of character (one without a model: nobody
// stands there).
void BuildScreenFigures(GYO::Engine::Orchestration::WorldSetup& setup, const character::CharacterDefinition& player,
                        std::vector<std::optional<FigurePlace>> places);

} // namespace object_fps_pvp::client
