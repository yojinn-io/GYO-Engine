#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// The kinds of character the game has (characters/characters.json, version 2; monster-body declaration 3.1). A kind goes
// by its place in the list while the game runs and on the wire, and by its id in every file: a kind added to the list
// moves no other file's words.
//
//   { "version": 2, "player": "player", "characters": ["player/character.json", "hooded_spirit/character.json"] }
struct CharacterList final {
    // Each kind's character.json, under characters/, in order.
    std::vector<std::string> files;
    // The id of the one the players play; whether one has it is known once they are read (character::LoadCharacters).
    std::string player;
    friend bool operator==(const CharacterList&, const CharacterList&) = default;
};

inline constexpr std::size_t kMaxCharacterKinds = std::numeric_limits<std::uint8_t>::max();

// Reads the character list. nullopt with error: not version 2, a member missing or unknown, not 1 to
// kMaxCharacterKinds characters, a file that is not a path inside the content or is there twice, or an empty player.
[[nodiscard]] std::optional<CharacterList> ParseCharacterList(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
