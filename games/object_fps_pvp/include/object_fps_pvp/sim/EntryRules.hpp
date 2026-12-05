#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// Whether a game takes the player's carried items from the save (a stage's "entry" rules, required; safehouse research
// #414 6.2, map-is-map declaration 4): carried, the save's carried items come in (the single player's room reads them; a
// Client hands them in to the Match, which seats the player once they come) and what the player has when the game ends
// is written back into the save; not carried, nothing comes from the save (the Match seats a connection at once and
// takes no hand-in) and the game neither reads nor writes the save. What a program itself gives a World to enter with
// (world::WorldOptions::carried) is not the save's, and these rules do not speak of it.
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
