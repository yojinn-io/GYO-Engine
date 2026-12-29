#pragma once

// What a monster point brings out (monster-body declaration 3.3): a scene names an entry of this table by its id, and
// the entry says which kind of character comes and what it thinks with, so the scenes stay as they are when an entry says
// more (a loot table).
//
//   spawns/spawns.json   version 1: { spawns: [file...] }    the entries' files, plain names next to it
//   spawns/<id>.json     version 2: { id, character, brain }
//     character: a name of characters/characters.json; brain (optional): an id of brains/brains.json (none: it stands
//     where it was put and does nothing)

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/sim/Brain.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

struct MonsterSpawn final {
    std::string id;
    // The kind that comes: its place in the table of kinds.
    std::uint8_t character = 0;
    // What it thinks with: its place in the table of brains (none: it does not think). Only the authority's: not in the
    // scene's digest, nor is what a brain says in any.
    std::optional<std::uint32_t> brain{};
    friend bool operator==(const MonsterSpawn&, const MonsterSpawn&) = default;
};

// Reads an entry's file against the kinds of character and the brains. nullopt with error: not version 2; a member missing
// or unknown; an id not of 1 to sim::kMaxContentIdBytes bytes; a character that is not in the list or is the players'; one
// with a model (nothing poses a monster yet, and its shapes hang on bones); a brain that is not in the list, one that
// goes or turns (sim::Moves) for a character without a movement, or one that names an attack the character has not.
[[nodiscard]] std::optional<MonsterSpawn> ParseMonsterSpawn(std::string_view text, const character::CharacterTable& characters,
                                                            std::span<const sim::Brain> brains, std::string& error);

// Reads spawns/spawns.json under root (the game's asset directory) and the files it lists. nullopt with error naming the
// file and what was wrong: also two entries of one id.
[[nodiscard]] std::optional<std::vector<MonsterSpawn>> LoadMonsterSpawns(const std::string& root, const character::CharacterTable& characters,
                                                                         std::span<const sim::Brain> brains, std::string& error);

} // namespace object_fps_pvp::world
