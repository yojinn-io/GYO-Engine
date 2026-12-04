#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// Whether a game takes the player's carried items from the save (a stage's "entry" rules, required; safehouse research
// #414 6.2, map-is-map declaration 4): carried, the player enters with the save's carried items (the single player reads
// them; a Client hands them in to the Match, which seats the player once they come) and what the player has when the
// game ends is written back into the save; not carried, the player enters with nothing and the game neither reads nor
// writes the save.
//
//   { "version": 1, "carried": true }
struct EntryRules final {
    bool carried = false;
    friend bool operator==(const EntryRules&, const EntryRules&) = default;
};

// Reads the entry rules. nullopt with error naming the key: not version 1, no carried or one that is not true or false,
// or a member the rules do not have.
[[nodiscard]] std::optional<EntryRules> ParseEntryRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
