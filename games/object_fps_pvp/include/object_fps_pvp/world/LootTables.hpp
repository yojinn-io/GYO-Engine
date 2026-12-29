#pragma once

// The loot tables as read (loot-tables declaration 2.1): what a source of loot may give, each item by its index in the
// item table. Only the data, so what holds the content (GameRules, GameContent) needs none of the rolling; the file
// format, the reader and the roll are world/Loot.hpp's.

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace object_fps_pvp::world {

// A whole number from least to most, both included.
struct LootRange final {
    std::uint32_t least = 0;
    std::uint32_t most = 0;
    friend bool operator==(const LootRange&, const LootRange&) = default;
};

// An entry that gives nothing.
struct LootNothing final {
    friend bool operator==(const LootNothing&, const LootNothing&) = default;
};

// An entry that gives one item of a definition (an index into the item table): the rounds in its magazine (a weapon
// with one; 0 to 0 for others) and how many its stack holds (an item that stacks; 0 to 0 for others).
struct LootItem final {
    std::uint32_t definition = 0;
    LootRange rounds;
    LootRange count;
    friend bool operator==(const LootItem&, const LootItem&) = default;
};

// An entry that rolls another table whole (its index in the loot tables: always one before the table that names it).
struct LootTableRef final {
    std::uint32_t table = 0;
    friend bool operator==(const LootTableRef&, const LootTableRef&) = default;
};

// One thing a pool's roll may pick; its chance is its weight over the pool's sum.
struct LootEntry final {
    std::uint32_t weight = 0;
    std::variant<LootNothing, LootItem, LootTableRef> gives;
    friend bool operator==(const LootEntry&, const LootEntry&) = default;
};

// Entries rolled together: rolls times, each roll on its own (an entry may be picked again).
struct LootPool final {
    LootRange rolls;
    std::vector<LootEntry> entries;
    friend bool operator==(const LootPool&, const LootPool&) = default;
};

// A table: every pool is rolled, in order. maxItems: the most items one roll of the table can give.
struct LootTable final {
    std::string id;
    std::vector<LootPool> pools;
    std::uint32_t maxItems = 0;
    friend bool operator==(const LootTable&, const LootTable&) = default;
};

// A listed file that did not read (a loot table, a monster's spawn): what names it is not wrong for that. id: none when not even that reads, and
// any id not found may be its.
struct UnreadRecord final {
    std::optional<std::string> id;
    // The file that is wrong (from the content's root): its own, or the one it was not read because of.
    std::string because;
};

} // namespace object_fps_pvp::world
