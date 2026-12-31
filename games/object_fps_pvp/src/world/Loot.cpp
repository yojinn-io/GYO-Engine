#include "object_fps_pvp/world/Loot.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/SplitMix64.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "world/ContentLists.hpp"
#include "world/ContentReading.hpp"
#include "world/ItemContentFields.hpp"
#include "world/Overloaded.hpp"
#include "world/Random.hpp"
#include "world/Records.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <variant>

namespace object_fps_pvp::world {

namespace {

// What a table's file may name: the items, and the tables listed before it.
struct LootFileTables final {
    ItemTables items;
    std::span<const LootTable> before;
    std::span<const UnreadRecord> unread;
};
template <typename Fields>
using Table = data::FieldTable<Fields, LootFileTables>;

// The most items an entry gives when it is picked.
std::uint32_t MostOf(const LootEntry& entry, const std::span<const LootTable> before) {
    return std::visit(Overloaded{[](const LootNothing&) { return std::uint32_t{0}; }, [](const LootItem&) { return std::uint32_t{1}; },
                                 [&](const LootTableRef& other) { return before[other.table].maxItems; }},
                      entry.gives);
}

// The most items a table gives in one roll of it.
std::uint64_t MostOf(const LootTable& table, const std::span<const LootTable> before) {
    std::uint64_t most = 0;
    for (const LootPool& pool : table.pools) {
        std::uint32_t mostOfRoll = 0;
        for (const LootEntry& entry : pool.entries) mostOfRoll = std::max(mostOfRoll, MostOf(entry, before));
        most += std::uint64_t{pool.rolls.most} * mostOfRoll;
    }
    return most;
}

const Table<LootTable>& LootFields() {
    static const Table<LootTable> table = [] {
        const auto other = Table<LootTableRef>().Reference(
            "table", &LootTableRef::table, {"ドロップ表", "Loot table"}, LootTableList(),
            [](const std::string& id, const std::string& at, const LootFileTables& tables) {
                return LootTableNamed(tables.before, tables.unread, id, at + " '" + id + "' is not listed before this one in loot/loot.json");
            })
            .Help({"代わりに引く表。この表自身や、この表に戻ってくる表は使えません", "The table that is rolled instead: not this one, nor one that leads back to it"});
        const auto entry = Table<LootEntry>()
                               .Integer("weight", &LootEntry::weight, {"重み", "Weight"}, 1, {.min = 1.0, .max = kMaxLootWeight})
                               .Help({"出やすさ。2 なら、1 のものの 2 倍出やすくなります", "How likely it is: one with 2 comes twice as often as one with 1"})
                               .Case("item", &LootEntry::gives, {"アイテム", "An item"}, ItemContentFields<LootItem, LootFileTables>())
                               .Case("table", &LootEntry::gives, {"別のドロップ表", "Another table"}, other)
                               .Case("nothing", &LootEntry::gives, {"何も出ない", "Nothing"},
                                     Table<LootNothing>()
                                         .Mark("nothing", {"何も出ない", "Nothing"})
                                         .Help({"はずれ。何も出ません", "Nothing comes out"}));
        const auto pool = Table<LootPool>()
                              // Also for a pool that gives nothing: the rolls are work all the same.
                              .Span("rolls", &LootPool::rolls, {"引く回数", "Rolls"},
                                    {.range = {.min = 0.0, .max = kMaxLootRolls}, .initial = {1, 1}, .refusal = "is not 0 to " + std::to_string(kMaxLootRolls)})
                              .Help({"「出るもの」からこの回数だけ選びます。2 つの数が違えば、その間のどれかの回数です", "How many times one of the entries is picked: with two numbers, any from the one to the other"})
                              .List("entries", &LootPool::entries, {"出るもの", "Entries"}, data::GroupElement({"出るもの", "Entry"}, entry),
                                    {.min = 1, .chances = "weight"})
                              .Help({"1 回引くごとに、この中のどれか 1 つが出ます", "Each roll gives one of these"});
        return Table<LootTable>()
            .Version(1)
            .Id("id", &LootTable::id, {"ID", "Id"}, sim::kMaxContentIdBytes)
            .List("pools", &LootTable::pools, {"くじ", "Pools"}, data::GroupElement({"くじ", "Pool"}, pool), {.min = 1})
            .Help({"上から順に、全部のくじを引きます", "Every pool is rolled, one after the other"})
            .Rule("id", {"同じIDのドロップ表があります", "Another loot table has this id"},
                  [](const LootTable& read, const LootFileTables& tables) {
                      return FindLootTable(tables.before, read.id) ? std::optional("another loot table has the id '" + read.id + "'") : std::nullopt;
                  })
            .Rule("pools", {"一度に出るアイテムが多すぎます", "Too many items at once"},
                  [](const LootTable& read, const LootFileTables& tables) {
                      const std::uint64_t most = MostOf(read, tables.before);
                      return most > kMaxLootItems ? std::optional("can give " + std::to_string(most) + " items; at most " + std::to_string(kMaxLootItems))
                                                  : std::nullopt;
                  })
            // Besides being of no use: tables of such tables could multiply their rolls without the items' limit stopping them.
            .Rule("pools", {"アイテムが一つも出ません", "It never gives an item"}, [](const LootTable& read, const LootFileTables& tables) {
                return MostOf(read, tables.before) == 0 ? std::optional<std::string>("never gives an item") : std::nullopt;
            });
    }();
    return table;
}

// One of a range's numbers. (The remainder favours the low ones by less than one part in 2^32: a range has at most 2^32
// numbers, a pool's weights add up to far less than 2^64.)
std::uint32_t PickIn(const LootRange& range, std::uint64_t& state) {
    const std::uint64_t numbers = std::uint64_t{range.most} - range.least + 1;
    return range.least + static_cast<std::uint32_t>(sim::NextRandom(state) % numbers);
}

const LootEntry& PickEntry(const LootPool& pool, std::uint64_t& state) {
    std::uint64_t total = 0;
    for (const LootEntry& entry : pool.entries) total += entry.weight;
    std::uint64_t left = sim::NextRandom(state) % total;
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

data::RecordNote LootTableRecord() {
    return {.files = LootTableList(),
            .added = data::RecordNote::New{.file = "loot/{id}.json", .type = "text", .id = "object_fps_pvp.loot.{id}"},
            .id = "id",
            .referencedFirst = true,
            .fields = LootFields().Notes()};
}

std::optional<std::uint32_t> FindLootTable(const std::span<const LootTable> tables, const std::string_view id) {
    const auto found = std::find_if(tables.begin(), tables.end(), [&](const LootTable& table) { return table.id == id; });
    if (found == tables.end()) return std::nullopt;
    return static_cast<std::uint32_t>(found - tables.begin());
}

std::uint32_t LootTableNamed(const std::span<const LootTable> tables, const std::span<const UnreadRecord> unread, const std::string_view id,
                             const std::string& missing) {
    if (const auto found = FindLootTable(tables, id)) return *found;
    RefuseName(unread, id, missing);
}

namespace {

std::optional<LootTable> ParseTable(const std::string_view text, const LootFileTables& named, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        LootTable table = LootFields().Read(data::AsObject(document.Root(), "the loot table"), named, "the loot table");
        table.maxItems = static_cast<std::uint32_t>(MostOf(table, named.before));
        return table;
    });
}

std::optional<std::vector<std::string>> ParseLootList(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto files = data::ReadOrRefuse(refusal, [&] { return data::ParseFileList(text, "tables", "loot table", "a loot table file"); });
    error = std::move(refusal.detail);
    return files;
}

} // namespace

std::optional<LootTable> ParseLootTable(const std::string_view text, const ItemTables& items, const std::span<const LootTable> before, std::string& error) {
    data::Refusal refusal;
    auto table = ParseTable(text, {items, before, {}}, refusal);
    error = std::move(refusal.detail);
    return table;
}

LootTablesRead ReadLootTables(ContentReading& reading, const ItemTables& items) {
    LootTablesRead read;
    const auto parse = [&](const std::string_view text, data::Refusal& refusal) { return ParseTable(text, {items, read.tables, read.unread}, refusal); };
    ReadEach(reading, LootTableList(), ParseLootList, parse, read.tables, read.unread);
    return read;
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
