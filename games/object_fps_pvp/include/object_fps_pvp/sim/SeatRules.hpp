#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// How long the Match keeps a seat whose connection ended (the multiplayer end's "seat" rules, required there;
// disconnect-keep-seat declaration 4.3): the player stays where it is, and a connection of its user that comes back
// takes it over. hold_seconds: the seat is given up after them (the player departs); 0: no seat is kept (the player
// departs as its connection ends). Without hold_seconds the seat is kept until the game ends (its settlement makes a
// player still away depart).
//
//   { "version": 1 }                       kept until the game ends
//   { "version": 1, "hold_seconds": 30 }   kept for 30 s
struct SeatRules final {
    std::optional<double> holdSeconds;
    friend bool operator==(const SeatRules&, const SeatRules&) = default;
};

// Reads the seat rules. nullopt with error naming the key: not version 1, a hold_seconds that is not a finite number of
// 0 or more, or a member the rules do not have.
[[nodiscard]] std::optional<SeatRules> ParseSeatRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
