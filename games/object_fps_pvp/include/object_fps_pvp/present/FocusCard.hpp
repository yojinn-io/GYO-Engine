#pragma once

// The focus card (focus-card declaration 3.4): under the crosshair, what the interaction key does to what the view would
// use (the action), and up to two lines about it (an item's name and count). Its texts are ui/lines.json's; how it looks
// is ui/focus_card.json's. Presentation only: no rule reads them.

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::present {

// The most info lines a card has.
inline constexpr std::size_t kFocusCardInfoLines = 2;

// ui/focus_card.json (version 2): how far under the crosshair the card begins, the gap between its lines, how wide an
// info line is at most (a longer one goes on in the next line), each kind of line's text size and colour, and the hold's ring. None: the
// file is not there, and no card shows.
struct FocusCardSettings final {
    struct Text final {
        float textPixels{};
        std::array<float, 3> color{};
    };
    // The ring around the crosshair that fills while the interaction key is held (InteractHold::Progress): clockwise from
    // the top, what is left of it at restAlpha.
    struct Ring final {
        float radiusPixels{};
        float thicknessPixels{};
        float restAlpha{};
        std::array<float, 3> color{};
    };
    struct Layout final {
        float belowCrosshairPixels{};
        float lineGapPixels{};
        float maxWidthPixels{};
        Text action;
        Text info;
        Ring hold;
    };
    std::optional<Layout> layout;
};

// Every member is needed, and a member it does not know is an error.
[[nodiscard]] std::optional<FocusCardSettings> ParseFocusCardSettings(const std::string& text, std::string& error);

// What the settings do not write, one line each (a file that is there writes the whole card: none).
[[nodiscard]] std::vector<std::string> LeftOut(const FocusCardSettings& settings);

} // namespace object_fps_pvp::present
