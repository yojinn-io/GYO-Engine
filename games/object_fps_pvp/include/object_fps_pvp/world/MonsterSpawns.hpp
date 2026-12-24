#pragma once

// What a monster point brings out (monster-body declaration 3.3): a scene names an entry of this table by its id, and
// the entry says which kind of character comes, so the scenes stay as they are when an entry says more (a brain, a loot
// table).
//
//   spawns/spawns.json   version 1: { spawns: [file...] }    the entries' files, plain names next to it
//   spawns/<id>.json     version 1: { id, character }        character: a name of characters/characters.json

#include "object_fps_pvp/character/CharacterDefinition.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

inline constexpr std::size_t kMaxMonsterSpawnIdBytes = 64;

struct MonsterSpawn final {
    std::string id;
    // The kind that comes: its place in the table of kinds.
    std::uint8_t character = 0;
    friend bool operator==(const MonsterSpawn&, const MonsterSpawn&) = default;
};

// Reads an entry's file against the kinds of character. nullopt with error: not version 1; a member missing or unknown;
// an id not of 1 to kMaxMonsterSpawnIdBytes bytes; a character that is not in the list or is the players'; one with a
// model (nothing poses a monster yet, and its shapes hang on bones) or with a movement (nothing moves a monster yet).
[[nodiscard]] std::optional<MonsterSpawn> ParseMonsterSpawn(std::string_view text, const character::CharacterTable& characters, std::string& error);

// Reads spawns/spawns.json under root (the game's asset directory) and the files it lists. nullopt with error naming the
// file and what was wrong: also two entries of one id.
[[nodiscard]] std::optional<std::vector<MonsterSpawn>> LoadMonsterSpawns(const std::string& root, const character::CharacterTable& characters,
                                                                         std::string& error);

} // namespace object_fps_pvp::world
