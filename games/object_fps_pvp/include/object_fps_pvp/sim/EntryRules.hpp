#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// What a game does with the player's carried items of the save (a stage's "entry" rules, required; safehouse research
// #414 6.2, map-is-map declaration 4; pvp-safehouse-body declaration 4.1). What a program itself gives a World to enter
// with (world::WorldOptions::carried) is not the save's, and these rules do not speak of it.
//
//   None    nothing comes from the save (the Match seats a connection at once and takes no hand-in), and the game neither
//           reads nor writes the save;
//   Taken   the save's carried items come in (the single player's room reads them; a Client hands them in to the Match,
//           which seats the player once they come) and what the player has when the game ends is written back;
//   Worn    the player wears a copy of the save's carried items (world/WearItems.hpp): seated at once as None, and never
//           written back. The save stays the one place the items are, so only a change of the save changes what is worn:
//           in the World nothing moves, reloads, spends or refills it, and the stage's player_actions let nothing be
//           dropped or taken (LoadRules refuses others). The stage's death rule leaves the items on the player
//           (ItemsOnDeath::Keep): what a corpse took would be worn a second time.
enum class CarriedEntry : std::uint8_t { None = 0, Taken = 1, Worn = 2 };

//   { "version": 2, "carried": "none" | "taken" | "worn" }
struct EntryRules final {
    CarriedEntry carried = CarriedEntry::None;
    [[nodiscard]] bool Takes() const noexcept { return carried == CarriedEntry::Taken; }
    [[nodiscard]] bool Wears() const noexcept { return carried == CarriedEntry::Worn; }
    friend bool operator==(const EntryRules&, const EntryRules&) = default;
};

// Reads the entry rules. nullopt with error naming the key: not version 2, no carried or one that is none of the three,
// or a member the rules do not have.
[[nodiscard]] std::optional<EntryRules> ParseEntryRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
