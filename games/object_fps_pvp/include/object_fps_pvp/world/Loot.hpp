#pragma once

// The loot tables' files and their roll (loot-tables declaration 2.1 to 2.3). A table says what a source of loot may
// give and how likely; the authority rolls it, and whoever asks for the roll decides where the items go (a pickup point
// on the ground, a chest its slots; later a monster's corpse).
//
//   loot/loot.json    version 1: { tables: [file...] }   the table files, plain names next to it, in order
//   loot/<id>.json    version 1: { id, pools: [{ rolls: [least, most], entries: [entry...] }...] }
//                     entry: { weight, and exactly one of
//                              item: its id, with rounds: [least, most] (a weapon with a magazine) or
//                                    count: [least, most] (an item that stacks)
//                              table: the id of a table listed before this one, rolled whole
//                              nothing: true }
//
// A table names only tables listed before it, so no table can reach itself and what each may give at most is known when
// it is read. (The shape is Minecraft's loot table: pools, rolls, weights, nested tables, empty entries.)

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/LootTables.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// The most rolls of a pool, the most items a table gives, and the largest weight of an entry.
inline constexpr std::uint32_t kMaxLootRolls = 64;
inline constexpr std::uint32_t kMaxLootItems = 64;
inline constexpr std::uint32_t kMaxLootWeight = 1'000'000;

// Reads a table file, against the items it names and the tables listed before it. nullopt with error naming the member
// (pools[i].entries[j].item...): not version 1; an id not of 1 to 64 bytes or one of the tables before's; no pool, or a
// pool without entries; rolls not in 0 to kMaxLootRolls; a weight not in 1 to kMaxLootWeight; an entry that is not
// exactly one of item, table and nothing; an item's id that is no item's, its rounds or count missing, not its own or
// outside what the item takes; a range whose first is more than its second; a table not listed before this one; a
// table that can give more than kMaxLootItems items, or never gives any; another member.
[[nodiscard]] std::optional<LootTable> ParseLootTable(std::string_view text, const ItemTables& items, std::span<const LootTable> before,
                                                      std::string& error);

// Reads loot/loot.json under root (the game's asset directory) and the tables it lists. nullopt with error naming the
// file and what was wrong.
[[nodiscard]] std::optional<std::vector<LootTable>> LoadLootTables(const std::string& root, const ItemTables& items, std::string& error);

// The index of the table whose id this is (nullopt: none).
[[nodiscard]] std::optional<std::uint32_t> FindLootTable(std::span<const LootTable> tables, std::string_view id);

// A table's values (the rules digest takes every table's: both ends must know the same chances).
void HashValue(K::Hasher& h, const LootTable& v);

// What kind of source rolls. Part of the key, so two sources of one number do not roll alike; the values are part of
// what a seed gives, so a new kind takes the next one.
enum class LootSource : std::uint8_t { PickupPoint = 1, Chest = 2 };

// What decides a roll: the World's seed, which source rolls (its kind and its number) and how many times it rolled
// before. One key gives one result on every platform, and no state is kept between rolls: the order the sources roll in
// changes nothing.
struct LootKey final {
    std::uint64_t seed = 0;
    LootSource source = LootSource::PickupPoint;
    std::uint64_t id = 0;
    std::uint64_t rolled = 0;
};

// Rolls a table (an index into tables): the items it gives, in the order they were picked, each as an item entity is
// made with (PlanInstance). items: the tables the loot tables were read against.
[[nodiscard]] std::vector<ItemInstance> RollLoot(std::span<const LootTable> tables, const ItemTables& items, std::uint32_t table, const LootKey& key);

// The seed the World rolls with (LootSeedOf, from WorldOptions::lootSeed). Only at the end that has the authority: a Client's stays 0,
// and nothing the Match sends says it (a Client that knew it could work out what lies in what it has not opened).
struct LootSeed final {
    static constexpr bool kInSummary = false;
    std::uint64_t value = 0;
};

// The seed of the World played after moving on `moves` times (0: the first, and a World with no expedition), from the
// one drawn: each World rolls its own loot, also one that plays an arena again.
[[nodiscard]] std::uint64_t LootSeedOf(std::uint64_t drawn, std::uint64_t moves);

} // namespace object_fps_pvp::world
