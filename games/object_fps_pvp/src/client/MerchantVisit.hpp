#pragma once

// The merchant met: written as E opens its talk (FocusCardView.cpp UseFocus), read by its pages (ClientWorld.cpp).

#include <cstddef>
#include <optional>
#include <string>

namespace object_fps_pvp::client {

// The merchant met (its id, as the scene's merchant names it), the offer picked in its shop and the shop's last result.
struct MerchantVisit final {
    static constexpr bool kInSummary = false;
    std::string merchant;
    std::size_t picked = 0;
    std::optional<std::size_t> focusedRow;  // the row that had the focus last
    std::string result;
};

} // namespace object_fps_pvp::client
