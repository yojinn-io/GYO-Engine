#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// What a game does with the player's carried items of the save (a stage's "entry" rules, required; safehouse research
// #414 6.2, map-is-map declaration 4). What a program itself gives a World to enter
// with (world::WorldOptions::carried) is not the save's, and these rules do not speak of it.
//
//   None    nothing comes from the save (the Match seats a connection at once and takes no hand-in), and the game writes
//           nothing into the save (its stash chests show the stash, and nothing goes in or out);
//   Taken   the save's carried items come in (the single player's room reads them; a Client hands them in to the Match,
//           which seats the player once they come) and what the player has when the game ends is written back.
enum class CarriedEntry : std::uint8_t { None = 0, Taken = 1 };

//   { "version": 2, "carried": "none" | "taken" }
struct EntryRules final {
    CarriedEntry carried = CarriedEntry::None;
    [[nodiscard]] bool Takes() const noexcept { return carried == CarriedEntry::Taken; }
    friend bool operator==(const EntryRules&, const EntryRules&) = default;
};

// Reads the entry rules. nullopt with error naming the key: not version 2, no carried or one that is neither of the two,
// or a member the rules do not have.
[[nodiscard]] std::optional<EntryRules> ParseEntryRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
