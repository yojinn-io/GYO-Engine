#pragma once

#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::present {

// The texts of the game's interface (ui/lines.json; focus-card declaration 3.3): each a line id and its text, the text
// with placeholders ({name}) the game fills. Presentation only: no rule reads them, the rules digest does not take them.
// A line's id says what it is by its first part: prompt.* what the interaction key does now, item.* how an item reads.
//
//   { "version": 1, "lines": [ { "line": "prompt.pickup", "text": "[{key}] 拾う" },
//                              { "line": "item.count", "text": "{name} ×{count}" } ] }

// The lines the game knows. Another line: a value here and its row in the table (UiLines.cpp).
enum class UiLine : std::uint8_t {
    DoorOpen,        // prompt.door.open: {key}
    DoorClose,       // prompt.door.close: {key}
    Pickup,          // prompt.pickup: {key}
    PickupFull,      // prompt.pickup.full
    Search,          // prompt.search: {key}
    Searching,       // prompt.searching
    Merchant,        // prompt.merchant: {key}
    Stash,           // prompt.stash: {key}
    Deploy,          // prompt.deploy: {key}
    DeployTogether,  // prompt.deploy.together: {key}, {ready}, {needed}
    ItemCount,       // item.count: {name}, {count}
    ItemRounds,      // item.rounds: {name}, {rounds}
    Count,           // not a line: how many there are
};
inline constexpr std::size_t kUiLines = static_cast<std::size_t>(UiLine::Count);

// A line's id (what the file names it by).
[[nodiscard]] std::string_view LineId(UiLine line) noexcept;

// What the file writes: each line's text (none: the file does not write it, and what it says does not show).
struct UiLines final {
    std::array<std::optional<std::string>, kUiLines> texts{};
};

// The longest text, in bytes.
inline constexpr std::size_t kMaxUiTextBytes = 256;

// Parses ui/lines.json (version 1); nullopt with an error naming the line otherwise: a line the game does not know, a
// line twice, a member other than line and text, a text not of 1 to 256 bytes, or a placeholder the line does not have
// (or a brace that opens or closes none).
[[nodiscard]] std::optional<UiLines> ParseUiLines(const std::string& text, std::string& error);

// What the file does not write, one line each: the line and so what does not show.
[[nodiscard]] std::vector<std::string> LeftOut(const UiLines& lines);

// A placeholder's value.
struct Filled final {
    std::string_view placeholder;
    std::string value;
};

// The line's text with each of its placeholders replaced by its value (every placeholder the line has is given: the
// program's error otherwise); nullopt: the file does not write the line.
[[nodiscard]] std::optional<std::string> Say(const UiLines& lines, UiLine line, std::initializer_list<Filled> values);

// How an item reads with its count (a stack's) or its rounds (a weapon's; 0: neither, as a save writes them): item.count
// or item.rounds with its name, or the name alone (neither, or the file does not write that line).
[[nodiscard]] std::string ItemLabel(const UiLines& lines, std::string_view name, std::uint32_t rounds, std::uint32_t count);

// The name an item of the table reads as (its name's text); an id not in the table, the id itself (a save's item the
// game no longer has).
[[nodiscard]] std::string ItemName(const std::vector<sim::ItemDefinition>& items, std::string_view id);

} // namespace object_fps_pvp::present
