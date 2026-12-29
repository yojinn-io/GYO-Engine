#pragma once

// What a monster point brings out (monster-body declaration 3.3): a scene names an entry of this table by its id, and
// the entry says which kind of character comes, what it thinks with and what it leaves when it dies, so the scenes stay as
// they are when an entry changes.
//
//   spawns/spawns.json   version 1: { spawns: [file...] }    the entries' files, plain names next to it
//   spawns/<id>.json     version 3: { id, character, brain, loot: { table, to, seconds } }
//     character: a name of characters/characters.json; brain (optional): an id of brains/brains.json (none: it stands
//     where it was put and does nothing)
//     loot (optional; none: it leaves nothing): table, an id of loot/loot.json; to, "corpse" (left out: this) or "ground";
//     seconds, how long the corpse or the items lie there (left out: as long as the match; a point that brings its monster
//     out again needs them, world/Monsters.cpp)

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/world/LootTables.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// Where what a monster leaves goes: into the slots of its corpse, or onto the ground around it. (The values are hashed.)
enum class LootPlace : std::uint8_t { Corpse = 1, Ground = 2 };

// What a monster leaves when it dies: a roll of a loot table (its place in the content's), where, and how long it lies
// there (nullopt: as long as the match).
struct MonsterLoot final {
    std::uint32_t table = 0;
    LootPlace to = LootPlace::Corpse;
    std::optional<double> seconds{};
    friend bool operator==(const MonsterLoot&, const MonsterLoot&) = default;
};

struct MonsterSpawn final {
    std::string id;
    // The kind that comes: its place in the table of kinds.
    std::uint8_t character = 0;
    // What it thinks with: its place in the table of brains (none: it does not think). Only the authority's: not in the
    // scene's digest, nor is what a brain says in any.
    std::optional<std::uint32_t> brain{};
    std::optional<MonsterLoot> loot{};
    friend bool operator==(const MonsterSpawn&, const MonsterSpawn&) = default;
};

// Reads an entry's file against the kinds of character, the brains and the loot tables. nullopt with error: not version 3; a member missing
// or unknown; an id not of 1 to sim::kMaxContentIdBytes bytes; a character that is not in the list or is the players'; one
// with a model (nothing poses a monster yet, and its shapes hang on bones); a brain that is not in the list, one that
// goes or turns (sim::Moves) for a character without a movement, or one that names an attack the character has not; a loot
// table that is not in the list, a place that is neither, seconds not positive, or a corpse for a character without
// corpse_slots or whose table can give more items than those: a roll always fits.
[[nodiscard]] std::optional<MonsterSpawn> ParseMonsterSpawn(std::string_view text, const character::CharacterTable& characters,
                                                            std::span<const sim::Brain> brains, std::span<const LootTable> loot, std::string& error);

// Reads spawns/spawns.json under root (the game's asset directory) and the files it lists. nullopt with error naming the
// file and what was wrong: also two entries of one id.
[[nodiscard]] std::optional<std::vector<MonsterSpawn>> LoadMonsterSpawns(const std::string& root, const character::CharacterTable& characters,
                                                                         std::span<const sim::Brain> brains, std::span<const LootTable> loot, std::string& error);

} // namespace object_fps_pvp::world
