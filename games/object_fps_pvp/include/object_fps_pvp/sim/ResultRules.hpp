#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// What becomes of a game's result (a mode's "result" rules, required; save-loadout declaration 6.5): whether the items
// a player has when its game ends are written back into its save's carried list. Not written back: the save keeps what
// it had (the game changes nothing). How a game ends is not here.
//
//   { "version": 1, "write_back": true }
struct ResultRules final {
    bool writeBack = false;
    friend bool operator==(const ResultRules&, const ResultRules&) = default;
};

// Reads the result rules. nullopt with error naming the key: not version 1, no write_back or one that is not true or
// false, or a member the rules do not have.
[[nodiscard]] std::optional<ResultRules> ParseResultRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
