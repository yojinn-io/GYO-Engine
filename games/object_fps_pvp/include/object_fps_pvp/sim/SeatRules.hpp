#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// How long the Match keeps a seat whose connection ended (a mode's "seat" rules, required; disconnect-keep-seat
// declaration 4.3): the player stays where it is for hold_seconds, and a connection of its user that comes back within
// them takes it over; after them the player departs. 0: no seat is kept (the player departs as its connection ends).
//
//   { "version": 1, "hold_seconds": 0 }
struct SeatRules final {
    double holdSeconds = 0.0;
    friend bool operator==(const SeatRules&, const SeatRules&) = default;
};

// Reads the seat rules. nullopt with error naming the key: not version 1, no hold_seconds or one that is not a finite
// number of 0 or more, or a member the rules do not have.
[[nodiscard]] std::optional<SeatRules> ParseSeatRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
