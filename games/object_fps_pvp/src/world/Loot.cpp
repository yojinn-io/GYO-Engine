#include "object_fps_pvp/world/Loot.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "world/ContentText.hpp"
#include "world/ItemContentJson.hpp"
#include "world/Overloaded.hpp"

#include "engine/base/Assert.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <variant>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;

namespace {

// [least, most]: two whole numbers of 32 bits, the first not more than the second.
LootRange ReadRange(const Json::Value& value, const std::string& at) {
    const auto pair = value.AsArray();
    if (!pair) throw std::runtime_error(at + " is not an array");
    std::vector<std::uint32_t> ends;
    for (const auto end : pair.value()) ends.push_back(data::Unsigned32(end, at));
    if (ends.size() != 2) throw std::runtime_error(at + " is not [least, most]");
    if (ends[0] > ends[1]) {
        throw std::runtime_error(at + " [" + std::to_string(ends[0]) + ", " + std::to_string(ends[1]) + "]: the first is more than the second");
    }
    return LootRange{ends[0], ends[1]};
}

LootItem ReadLootItem(const Json::ObjectView& entry, const ItemTables& items, const std::string& at) {
    LootItem item;
    item.definition = ReadItemNamed(entry, items, at);
    if (data::HasMember(entry, "rounds")) item.rounds = ReadRange(data::Member(entry, "rounds"), at + ".rounds");
    if (data::HasMember(entry, "count")) item.count = ReadRange(data::Member(entry, "count"), at + ".count");
    // What an item takes has no gaps, so a range whose two ends it takes is taken whole.
    std::string reason;
    if (!PlanInstance(items, item.definition, item.rounds.least, item.count.least, reason) ||
        !PlanInstance(items, item.definition, item.rounds.most, item.count.most, reason)) {
        throw std::runtime_error(at + ": " + reason);
    }
    return item;
}

LootEntry ReadEntry(const Json::ObjectView& json, const ItemTables& items, const std::span<const LootTable> before, const std::string& at) {
    data::OnlyMembers(json, {"weight", "item", "rounds", "count", "table", "nothing"}, at);
    LootEntry entry;
    // Read as a number first: a fraction or a negative one is a weight out of range, not a kind of its own.
    const double weight = data::Number(data::Member(json, "weight"), at + ".weight");
    if (!(weight >= 1.0 && weight <= kMaxLootWeight) || weight != static_cast<double>(static_cast<std::uint32_t>(weight))) {
        throw std::runtime_error(at + ".weight is not a whole number from 1 to " + std::to_string(kMaxLootWeight));
    }
    entry.weight = static_cast<std::uint32_t>(weight);
    const int kinds = (data::HasMember(json, "item") ? 1 : 0) + (data::HasMember(json, "table") ? 1 : 0) + (data::HasMember(json, "nothing") ? 1 : 0);
    if (kinds != 1) throw std::runtime_error(at + " names " + std::to_string(kinds) + " of item, table and nothing: exactly one");
    if (data::HasMember(json, "item")) {
        entry.gives = ReadLootItem(json, items, at);
        return entry;
    }
    if (data::HasMember(json, "rounds") || data::HasMember(json, "count")) throw std::runtime_error(at + ": rounds and count are an item's");
    if (data::HasMember(json, "table")) {
        const std::string id = data::String(data::Member(json, "table"), at + ".table");
        const std::optional<std::uint32_t> table = FindLootTable(before, id);
        if (!table) throw std::runtime_error(at + ".table '" + id + "' is not listed before this one in loot/loot.json");
        entry.gives = LootTableRef{*table};
        return entry;
    }
    if (!data::Boolean(data::Member(json, "nothing"), at + ".nothing")) throw std::runtime_error(at + ".nothing is not true");
    return entry;
}

// The most items an entry gives when it is picked.
std::uint32_t MostOf(const LootEntry& entry, const std::span<const LootTable> before) {
    return std::visit(Overloaded{[](const LootNothing&) { return std::uint32_t{0}; }, [](const LootItem&) { return std::uint32_t{1}; },
                                 [&](const LootTableRef& other) { return before[other.table].maxItems; }},
                      entry.gives);
}

// SplitMix64 (Steele, Lea and Flood 2014): the next number of the sequence that begins at state. Whole numbers only, and
// not the standard library's distributions, whose results are each library's own.
std::uint64_t NextRandom(std::uint64_t& state) {
    state += 0x9E3779B97F4A7C15ULL;
    std::uint64_t mixed = state;
    mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31U);
}

// One of a range's numbers. (The remainder favours the low ones by less than one part in 2^32: a range has at most 2^32
// numbers, a pool's weights add up to far less than 2^64.)
std::uint32_t PickIn(const LootRange& range, std::uint64_t& state) {
    const std::uint64_t numbers = std::uint64_t{range.most} - range.least + 1;
    return range.least + static_cast<std::uint32_t>(NextRandom(state) % numbers);
}

const LootEntry& PickEntry(const LootPool& pool, std::uint64_t& state) {
    std::uint64_t total = 0;
    for (const LootEntry& entry : pool.entries) total += entry.weight;
    std::uint64_t left = NextRandom(state) % total;
    for (const LootEntry& entry : pool.entries) {
        if (left < entry.weight) return entry;
        left -= entry.weight;
    }
    GYO_ASSERT(false && "a number below the weights' sum falls in one of them");
    return pool.entries.back();
}

void RollInto(const std::span<const LootTable> tables, const ItemTables& items, const std::uint32_t table, std::uint64_t& state,
              std::vector<ItemInstance>& made) {
    for (const LootPool& pool : tables[table].pools) {
        const std::uint32_t rolls = PickIn(pool.rolls, state);
        for (std::uint32_t roll = 0; roll < rolls; ++roll) {
            std::visit(Overloaded{[](const LootNothing&) {},
                                  [&](const LootItem& item) {
                                      const std::uint32_t rounds = PickIn(item.rounds, state);
                                      const std::uint32_t count = PickIn(item.count, state);
                                      std::string reason;
                                      std::optional<ItemInstance> instance = PlanInstance(items, item.definition, rounds, count, reason);
                                      GYO_ASSERT(instance.has_value() && "ParseLootTable checked both ends of every range");
                                      made.push_back(std::move(*instance));
                                  },
                                  [&](const LootTableRef& other) { RollInto(tables, items, other.table, state, made); }},
                       PickEntry(pool, state).gives);
        }
    }
}

void HashRange(K::Hasher& h, const LootRange& v) {
    HashValue(h, v.least);
    HashValue(h, v.most);
}

} // namespace

std::optional<std::uint32_t> FindLootTable(const std::span<const LootTable> tables, const std::string_view id) {
    const auto found = std::find_if(tables.begin(), tables.end(), [&](const LootTable& table) { return table.id == id; });
    if (found == tables.end()) return std::nullopt;
    return static_cast<std::uint32_t>(found - tables.begin());
}

std::optional<LootTable> ParseLootTable(const std::string_view text, const ItemTables& items, const std::span<const LootTable> before, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the loot table");
        data::OnlyMembers(json, {"version", "id", "pools"}, "the loot table");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        LootTable table;
        table.id = data::String(data::Member(json, "id"), "id");
        if (table.id.empty() || table.id.size() > sim::kMaxContentIdBytes) {
            throw std::runtime_error("id is 1 to " + std::to_string(sim::kMaxContentIdBytes) + " bytes");
        }
        if (FindLootTable(before, table.id)) throw std::runtime_error("another loot table has the id '" + table.id + "'");
        const auto pools = data::Member(json, "pools").AsArray();
        if (!pools) throw std::runtime_error("pools is not an array");
        std::uint64_t most = 0;
        for (const auto poolValue : pools.value()) {
            const std::string poolAt = "pools[" + std::to_string(table.pools.size()) + "]";
            const auto poolJson = data::AsObject(poolValue, poolAt);
            data::OnlyMembers(poolJson, {"rolls", "entries"}, poolAt);
            LootPool pool;
            pool.rolls = ReadRange(data::Member(poolJson, "rolls"), poolAt + ".rolls");
            // Also for a pool that gives nothing: the rolls are work all the same.
            if (pool.rolls.most > kMaxLootRolls) throw std::runtime_error(poolAt + ".rolls is not 0 to " + std::to_string(kMaxLootRolls));
            const auto entries = data::Member(poolJson, "entries").AsArray();
            if (!entries) throw std::runtime_error(poolAt + ".entries is not an array");
            std::uint32_t mostOfRoll = 0;
            for (const auto entryValue : entries.value()) {
                const std::string at = poolAt + ".entries[" + std::to_string(pool.entries.size()) + "]";
                pool.entries.push_back(ReadEntry(data::AsObject(entryValue, at), items, before, at));
                mostOfRoll = std::max(mostOfRoll, MostOf(pool.entries.back(), before));
            }
            if (pool.entries.empty()) throw std::runtime_error(poolAt + " has no entries");
            most += std::uint64_t{pool.rolls.most} * mostOfRoll;
            table.pools.push_back(std::move(pool));
        }
        if (table.pools.empty()) throw std::runtime_error("the table has no pools");
        if (most > kMaxLootItems) throw std::runtime_error("can give " + std::to_string(most) + " items; at most " + std::to_string(kMaxLootItems));
        // Besides being of no use: tables of such tables could multiply their rolls without the items' limit stopping them.
        if (most == 0) throw std::runtime_error("never gives an item");
        table.maxItems = static_cast<std::uint32_t>(most);
        return table;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<std::vector<LootTable>> LoadLootTables(const std::string& root, const ItemTables& items, std::string& error) {
    error.clear();
    GYO::Engine::IO::FS::NativeFileSystem fs;
    const std::string folder = root + "/loot/";
    const std::string listPath = folder + "loot.json";
    const auto listText = ReadContentText(fs, listPath, error);
    if (!listText) return std::nullopt;
    std::vector<std::string> files;
    try {
        files = data::ParseFileList(*listText, "tables", "loot table", "a loot table file");
    } catch (const std::exception& exception) {
        error = listPath + ": " + exception.what();
        return std::nullopt;
    }
    std::vector<LootTable> tables;
    for (const std::string& name : files) {
        const auto text = ReadContentText(fs, folder + name, error);
        if (!text) return std::nullopt;
        auto table = ParseLootTable(*text, items, tables, error);
        if (!table) {
            error = folder + name + ": " + error;
            return std::nullopt;
        }
        tables.push_back(std::move(*table));
    }
    return tables;
}

void HashValue(K::Hasher& h, const LootTable& v) {
    HashValue(h, v.id);
    HashValue(h, static_cast<std::uint64_t>(v.pools.size()));
    for (const LootPool& pool : v.pools) {
        HashRange(h, pool.rolls);
        HashValue(h, static_cast<std::uint64_t>(pool.entries.size()));
        for (const LootEntry& entry : pool.entries) {
            HashValue(h, entry.weight);
            // Each kind's number first: a table's index and an item's are not the same thing.
            std::visit(Overloaded{[&](const LootNothing&) { HashValue(h, 0); },
                                  [&](const LootItem& item) {
                                      HashValue(h, 1);
                                      HashValue(h, item.definition);
                                      HashRange(h, item.rounds);
                                      HashRange(h, item.count);
                                  },
                                  [&](const LootTableRef& other) {
                                      HashValue(h, 2);
                                      HashValue(h, other.table);
                                  }},
                       entry.gives);
        }
    }
}

std::vector<ItemInstance> RollLoot(const std::span<const LootTable> tables, const ItemTables& items, const std::uint32_t table, const LootKey& key) {
    GYO_ASSERT(table < tables.size());
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.loot/1"));
    HashValue(h, key.seed);
    HashValue(h, static_cast<std::uint8_t>(key.source));
    HashValue(h, key.id);
    HashValue(h, key.rolled);
    std::uint64_t state = Digest64(h);
    std::vector<ItemInstance> made;
    RollInto(tables, items, table, state, made);
    return made;
}

std::uint64_t LootSeedOf(const std::uint64_t drawn, const std::uint64_t moves) {
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.loot_seed/1"));
    HashValue(h, drawn);
    HashValue(h, moves);
    return Digest64(h);
}

} // namespace object_fps_pvp::world
