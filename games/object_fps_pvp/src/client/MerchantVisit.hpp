#pragma once

// The merchant met: written as E opens its talk (FocusCardView.cpp UseFocus), read by its pages (ClientWorld.cpp).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

// The merchant met (its id, as the scene's merchant names it), the offers it has in this game (StockOf, as its shop opened),
// the one picked of them and the shop's last result.
// asked: the last request for an offer into the World (StashRequests; 0: none), and what is said once it is given.
struct MerchantVisit final {
    static constexpr bool kInSummary = false;
    std::string merchant;
    std::vector<std::size_t> stock{};
    std::size_t picked = 0;
    std::optional<std::size_t> focusedRow{};  // the row that had the focus last
    std::string result{};
    std::uint64_t asked = 0;
    std::string givenText{};
};

} // namespace object_fps_pvp::client
