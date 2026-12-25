#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// The kinds of character the game has (characters/characters.json, version 1; monster-body declaration 3.1). A kind goes
// by its place in the list while the game runs and on the wire, and by its name in every file: a kind added to the list
// moves no other file's words.
//
//   { "version": 1, "player": "player", "characters": ["player", "hooded_spirit"] }
struct CharacterList final {
    // Each kind's folder under characters/, in order.
    std::vector<std::string> names;
    // Which of them the players play.
    std::uint8_t player = 0;
    friend bool operator==(const CharacterList&, const CharacterList&) = default;
};

inline constexpr std::size_t kMaxCharacterKinds = std::numeric_limits<std::uint8_t>::max();

// Reads the character list. nullopt with error: not version 1, a member missing or unknown, not 1 to
// kMaxCharacterKinds characters, a name that is not a plain folder name or is there twice, or a player that is none of
// them.
[[nodiscard]] std::optional<CharacterList> ParseCharacterList(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
