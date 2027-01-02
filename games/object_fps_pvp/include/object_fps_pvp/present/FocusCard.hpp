#pragma once

// The focus card: the one thing said under the crosshair (its place and look are the HUD's document's, ui/pvp_hud.json;
// its texts ui/lines.json's), and the ring around it that fills while the interaction key is held, the weapon reloads
// or an item is used (ui/focus_card.json). Presentation only: no rule reads them.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::present {

// ui/focus_card.json (version 4). None: the file is not there, and no ring shows.
struct FocusCardSettings final {
    // Clockwise from the top; what is left of it at restAlpha, on a dark ring edgePixels wider on each side.
    struct Ring final {
        float radiusPixels{}, widthPixels{}, edgePixels{};
        std::array<float, 3> edgeColor{};
        float edgeAlpha{};
        std::array<float, 3> restColor{};
        float restAlpha{};
        std::array<float, 3> holdColor{};
        std::array<float, 3> reloadColor{};
        std::array<float, 3> useColor{};
    };
    std::optional<Ring> ring;
};

// Every member is needed, and a member it does not know is an error.
[[nodiscard]] std::optional<FocusCardSettings> ParseFocusCardSettings(const std::string& text, std::string& error);

// What the settings do not write, one line each (a file that is there writes the whole ring: none).
[[nodiscard]] std::vector<std::string> LeftOut(const FocusCardSettings& settings);

// Which one thing the card says, the first of: a pickup asked for that did not come (Notice; the user's,
// v8-product-pvp-hud-pick-failure-first), what the view would use, what else came of the last hold (Notice), the bad effect
// just got, that no round is left to shoot, that the weapon wants reloading.
enum class CardSays : std::uint8_t { Nothing, Thing, Notice, Effect, NoRounds, Reload };
struct CardMoment final {
    bool thing = false;   // something is looked at that says what the key does
    bool notice = false;  // the last hold's outcome is still said
    bool failed = false;  // and it is that the pickup did not come
    bool effect = false;  // a bad effect was got a moment ago
    // Of the held weapon; without a magazine none of it says anything.
    bool magazine = false;
    std::uint32_t rounds = 0;
    std::uint32_t carried = 0;
    bool reloading = false;
    bool dry = false;     // the trigger was pulled on nothing a moment ago
    // What the stage lets the player do with it: it is not told to press a key that does nothing here.
    bool mayFire = false;
    bool mayReload = false;
};
[[nodiscard]] CardSays CardSaysOf(const CardMoment& moment) noexcept;

} // namespace object_fps_pvp::present
