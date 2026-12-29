#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::present {

// The labels over the heads of what the player sees (the other players' names, a target's or a monster's name and
// health bar): how they look and when they show. Presentation only: no rule reads them.
//
// A name shows only while the crosshair rests on its thing, and a little after (so a name cannot be used to find a
// thing nor to learn that one is there: it only says who the one aimed at is), smaller with distance.

// When a thing's health bar shows (not by the crosshair).
// Always: whenever it is seen (a boss). Engaged: while the own player is engaged with it: a hit of the own lately, or
// its health at or below the low mark; after the last hit it holds, then fades.
enum class OverheadPolicy : std::uint8_t { Always, Engaged };

// Each part is the file's member of its name; a part the file does not have does not show: no name: no names; no bar:
// no bars (neither: no label at all); no engaged: a bar shows only for OverheadPolicy::Always.
struct OverheadSettings final {
    struct Name final {
        float textPixels{};
        float maxWidthPixels{};  // a longer name is cut with an ellipsis
        std::array<float, 3> color{};
        // After the crosshair leaves a thing its name stays aimLingerSeconds, then fades over aimFadeSeconds.
        double aimLingerSeconds{};
        double aimFadeSeconds{};
        // A name is at its full size within scaleFullMetres, and smaller beyond as a thing in the world would be
        // (scaleFullMetres / distance), never below scaleMinimum.
        float scaleFullMetres{};
        float scaleMinimum{};
    };
    // The bar under the name: its size, the gap over it (to the name) and under it, its back, its fill and its fill at or
    // below Engaged::lowHealth.
    struct Bar final {
        float widthPixels{}, heightPixels{}, gapPixels{};
        std::array<float, 3> backColor{};
        float backAlpha{};
        std::array<float, 3> fillColor{};
        std::array<float, 3> lowColor{};
    };
    // What the label stands on: a name (with its bar) and a bar alone each have their own room around them.
    struct Plate final {
        std::array<float, 3> color{};
        float alpha{};
        float padTopPixels{}, padSidePixels{}, padBottomPixels{}, radiusPixels{};
        float barPadPixels{}, barRadiusPixels{};
    };
    // The label over a thing: there when the file has a name or a bar (ParseOverheadSettings makes it with at least
    // one of them), placed headClearanceMetres above the thing's anchor (a player's head, the top of a target).
    struct Label final {
        float headClearanceMetres{};
        Plate plate;
        std::optional<Name> name;
        std::optional<Bar> bar;
    };
    std::optional<Label> label;
    struct Engaged final {
        // A fraction of the whole health in (0, 1).
        float lowHealth{};
        double holdSeconds{};
        double fadeSeconds{};
    };
    std::optional<Engaged> engaged;
};

// Parses ui/overhead.json (version 3); nullopt with an error naming the member otherwise. A part it does not have is
// left out; a part it has is read whole, and a member it does not know is an error. head_clearance_metres and
// plate are needed with a name or a bar; without either they are not read into the settings.
[[nodiscard]] std::optional<OverheadSettings> ParseOverheadSettings(const std::string& text, std::string& error);

// What the settings do not write, one line each: the part and what so does not show.
[[nodiscard]] std::vector<std::string> LeftOut(const OverheadSettings& settings);

// The fraction of a health bar for milli-points of a whole (both in milli-points): the whole points a player reads
// (sim::DisplayPoints), so a thing with any health left never shows an empty bar. 0 when whole is 0.
[[nodiscard]] float HealthFraction(std::uint32_t milliPoints, std::uint32_t wholeMilliPoints) noexcept;

// The alpha of a health bar this frame, with the settings' bar part. health: the bar's fraction (none: no bar).
// lastOwnHit: when the own player last hit the thing (none: never), on the clock of now. engaged: the settings' engaged
// part (none: an Engaged bar does not show).
[[nodiscard]] float OverheadBarAlpha(OverheadPolicy policy, std::optional<float> health, std::optional<double> lastOwnHit,
                                     double nowSeconds, const std::optional<OverheadSettings::Engaged>& engaged) noexcept;

// The alpha of a name this frame. lastAimed: when the crosshair last rested on its thing (none: not since it was
// last let go of), on the clock of now.
[[nodiscard]] float AimedNameAlpha(std::optional<double> lastAimed, double nowSeconds, const OverheadSettings::Name& name) noexcept;

// The scale of a name whose thing is distanceMetres from the eye.
[[nodiscard]] float NameScale(float distanceMetres, const OverheadSettings::Name& name) noexcept;

} // namespace object_fps_pvp::present
