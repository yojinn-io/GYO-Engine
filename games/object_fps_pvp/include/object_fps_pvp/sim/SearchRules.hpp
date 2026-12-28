#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// How a player searches a holder that is no player -- a container lying on the ground, a corpse
// (inventory-i4-search declaration 4.3): rules/search_rules.json, rule kind "search", required at both ends.
//
//   search_rules.json   { "version": 1, "seconds": 0.5, "order": "slots" }
//
// seconds: how long each item takes to be revealed, the first one too. order: which item comes next -- "slots", the
// holder's slots in their order, a container's own items in pre-order before the next slot (the order items are put
// into a holder: world::ItemTree::InPlaceOrder), last what is inside a pack not worn (world::ItemTree::ShutAway).
enum class SearchOrder : unsigned char { Slots = 0 };

struct SearchRules final {
    double seconds = 0.0;
    SearchOrder order = SearchOrder::Slots;
    friend bool operator==(const SearchRules&, const SearchRules&) = default;
};

// Read the table. nullopt with error: not version 1, seconds missing or not a finite positive number, order missing or
// not one it knows, or another member.
[[nodiscard]] std::optional<SearchRules> ParseSearchRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
