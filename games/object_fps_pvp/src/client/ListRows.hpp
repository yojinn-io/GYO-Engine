#pragma once

// A page's list shown some rows at a time, a button over each row (the lobby's rooms, a merchant's offers): the row a
// node is the button of, how many pages the list fills, and the turn from one to the next.

#include "engine/kernel/Kernel.hpp"
#include "engine/ui/UiRoot.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace object_fps_pvp::client {

// rows: the ids of the buttons, from the top. nullopt: no node, or none of theirs.
[[nodiscard]] inline std::optional<std::size_t> RowOf(const GYO::Engine::Ui::UiRootState& page, const std::span<const std::string_view> rows,
                                                      const std::optional<GYO::Kernel::EntityId> node) {
    for (std::size_t row = 0; node && row < rows.size(); ++row) {
        if (page.Node(rows[row]) == node) return row;
    }
    return std::nullopt;
}

// At least one: an empty list is a page too.
[[nodiscard]] constexpr std::size_t PageCount(const std::size_t items, const std::size_t rows) noexcept {
    return std::max<std::size_t>(1, (items + rows - 1) / rows);
}

// The next index of count, or the one before, round: a list's pages, and what ◀ and ▶ choose among.
[[nodiscard]] constexpr std::size_t Turned(const std::size_t at, const std::size_t count, const bool next) noexcept {
    return (at + (next ? 1 : count - 1)) % count;
}

} // namespace object_fps_pvp::client
