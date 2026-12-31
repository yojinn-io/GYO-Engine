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
#include <string_view>
#include <vector>

namespace object_fps_pvp::present {

struct TooltipSettings final {
    double delaySeconds = 0.5;
    float rearmPixels = 5.0F;
    // From the pointer to the box's near corner, right and down (flipped to the other side when it does not fit).
    std::array<float, 2> offsetPixels{16.0F, 16.0F};
};

// Cells in rows of columns, rows of them a page (more go on the next page), step apart (the canvas's pixels), from the
// top left of their list.
struct SlotGrid final {
    std::uint32_t columns = 1;
    std::uint32_t rows = 1;
    std::array<float, 2> step{};
    friend bool operator==(const SlotGrid&, const SlotGrid&) = default;
};
[[nodiscard]] constexpr std::uint32_t PageSize(const SlotGrid& grid) noexcept { return grid.columns * grid.rows; }
// The place of the grid's index-th cell of a page.
[[nodiscard]] std::array<float, 2> PlaceIn(const SlotGrid& grid, std::uint32_t index) noexcept;

// Where the inventory page puts the slots (the lists and how a cell looks are the canvas's, ui/pvp_inventory.json). An
// equipment slot of the character has a place of its own, by its name: in the weapons' list (a wide cell) or the gear's
// (a square one). The character's other slots, what it wears and what is opened stand in grids, whose places are the
// canvas's. The pockets and the pack are one part of the page, the carried, which is moved whole: what the page is about
// stands on its left (pvp-pack-rules declaration 7), the equipment while nothing is opened, else what is carried. A
// corpse has the character's slots: each has its place there too, the pockets and the pack it wears their grids'.
enum class SlotList : std::uint8_t { Weapon, Gear };
struct SlotPlace final {
    std::string slot;
    SlotList list = SlotList::Gear;
    std::array<float, 2> at{};        // from its list's top left
    std::array<float, 2> atCorpse{};  // a corpse's, from the top left of the opened's list
    // While a holder is searched the equipment does not show, but a slot with this place: from the pockets' list's top left.
    std::optional<std::array<float, 2>> atSearched;
    friend bool operator==(const SlotPlace&, const SlotPlace&) = default;
};
struct CarriedPlace final {
    std::array<float, 2> at{};        // in the page's inv_stage, nothing opened
    std::array<float, 2> atOpened{};  // whatever is opened: a holder searched or the stash
    friend bool operator==(const CarriedPlace&, const CarriedPlace&) = default;
};
// The window of a container shut where it is, over the other column than the carried (none of what one drags to is hidden).
struct WindowPlace final {
    std::array<float, 2> at{};        // in the page's inv_stage, nothing opened
    std::array<float, 2> atOpened{};  // whatever is opened
    friend bool operator==(const WindowPlace&, const WindowPlace&) = default;
};
struct CorpsePlace final {
    std::array<float, 2> pocket{};  // where the grids begin, from the top left of the opened's list
    std::array<float, 2> pack{};
    friend bool operator==(const CorpsePlace&, const CorpsePlace&) = default;
};
struct InventoryLayout final {
    std::vector<SlotPlace> places;
    CarriedPlace carried;
    WindowPlace window;
    CorpsePlace corpse;
    SlotGrid pocket;
    SlotGrid pack;
    SlotGrid opened;
    // The place of the character's slot of this name (nullptr: it stands in the pockets' grid).
    [[nodiscard]] const SlotPlace* PlaceOf(std::string_view slot) const noexcept;
    friend bool operator==(const InventoryLayout&, const InventoryLayout&) = default;
};

// The inventory page's presentation file (ui/inventory.json): the tooltip's settings (none: no tooltip shows), where the
// slots stand (none: no slot shows) and within how long two clicks on an item are a double one (none: none is).
struct InventorySettings final {
    std::optional<TooltipSettings> tooltip;
    std::optional<InventoryLayout> layout;
    std::optional<double> doubleClickSeconds;
};
// Reads it (version 5: "double_click_seconds": not negative; "tooltip": delay_seconds, rearm_pixels, offset_pixels, each not negative; "places": by slot, list
// "weapon" or "gear", at, at_corpse and, or not, at_searched; "carried" and "window": each at and at_opened; "corpse": pocket and
// pack; "grids": pocket, pack and opened, each columns, rows and step; the last five come together); none, with error.
[[nodiscard]] std::optional<InventorySettings> ParseInventorySettings(const std::string& text, std::string& error);
// What it does not write, one line each.
[[nodiscard]] std::vector<std::string> LeftOut(const InventorySettings& settings);

// The quests' page's presentation file (ui/quests.json; quest-board declaration 4.7): where the player's items stand on its left
// side (places, and the pockets', the pack's and the stash's grids: CellsOf's; a window's is its canvas's, no corpse there), and
// how many letters of a quest's name are said within a sentence (0: all).
struct QuestPageSettings final {
    std::optional<InventoryLayout> layout;
    std::uint32_t nameLetters = 0;
};
// Reads it (version 1: "places": by slot, list and at; "grids": pocket, pack and opened; "name_letters": 1 or more; each needed); none, with
// error.
[[nodiscard]] std::optional<QuestPageSettings> ParseQuestPageSettings(const std::string& text, std::string& error);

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
