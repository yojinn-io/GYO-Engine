#pragma once

// The inventory's hover tooltip (inventory-i4-ui declaration 4.5), as pure functions: when it shows, where, and what it
// says. Which slot the pointer is over comes from the picking (the page's); the time is the real one (a pause or a slow
// motion does not hold it).
//
// It shows once the pointer has stayed over the same item for the delay; another item, or the pointer moving further
// than the re-arm distance from where the wait began, begins the wait again (Godot's tooltip timer,
// scene/main/viewport.cpp). Not while an item is dragged.

#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace object_fps_pvp::present {

struct TooltipSettings final {
    double delaySeconds = 0.5;
    float rearmPixels = 5.0F;
    // From the pointer to the box's near corner, right and down (flipped to the other side when it does not fit).
    std::array<float, 2> offsetPixels{16.0F, 16.0F};
};

// The inventory page's presentation file (ui/inventory.json): the tooltip's settings (none: no tooltip shows).
struct InventorySettings final {
    std::optional<TooltipSettings> tooltip;
};
// Reads it (version 1: "tooltip": delay_seconds, rearm_pixels, offset_pixels, each not negative); none, with error.
[[nodiscard]] std::optional<InventorySettings> ParseInventorySettings(const std::string& text, std::string& error);
// What it does not write, one line each.
[[nodiscard]] std::vector<std::string> LeftOut(const InventorySettings& settings);

// What the pointer is over: an item's place (its holder and slot) and where the pointer is, in the page's pixels.
struct TooltipHover final {
    std::uint64_t holder = 0;
    std::uint32_t slot = 0;
    float x = 0.0F;
    float y = 0.0F;
};

// The wait: over which place it began, where the pointer was then and when (real seconds). None: over no item.
struct TooltipWait final {
    std::optional<TooltipHover> began;
    double since = 0.0;
};

// The wait after this frame: hover is where the pointer is now (none: over no item, or an item dragged); now, the real
// time.
[[nodiscard]] TooltipWait FollowHover(const TooltipWait& wait, const std::optional<TooltipHover>& hover, double now, const TooltipSettings& settings);
// Whether the tooltip shows now.
[[nodiscard]] bool TooltipShows(const TooltipWait& wait, double now, const TooltipSettings& settings);

// The box's top-left corner for a box of size at the pointer, in a page of size page (all in pixels, y down): right of
// and below the pointer by the offset; past the right (bottom) edge, left of (above) it; past the other edge too, against
// the right (bottom) edge, and against the left (top) one when larger than the page.
[[nodiscard]] std::array<float, 2> PlaceTooltip(std::array<float, 2> pointer, std::array<float, 2> size, std::array<float, 2> page,
                                                const TooltipSettings& settings);

// What it says of an item: its label (name with a stack's count or a weapon's rounds: ItemLabel), its description (none:
// the item has none), and the colour of its swatch (the item's look; one not there, the looks' default).
struct TooltipContent final {
    std::string label;
    std::optional<std::string> description;
    std::array<float, 3> swatch{};
    friend bool operator==(const TooltipContent&, const TooltipContent&) = default;
};
[[nodiscard]] TooltipContent TooltipOf(const UiLines& lines, const sim::ItemDefinition& item, std::uint32_t rounds, std::uint32_t count,
                                       std::span<const sim::ItemLook> looks);

} // namespace object_fps_pvp::present
