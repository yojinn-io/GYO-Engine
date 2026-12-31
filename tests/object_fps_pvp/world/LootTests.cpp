// The loot tables (world/Loot.hpp; loot-tables declaration, judgments L1 to L8), from outside: what a table file may
// say, what a key rolls, and where the seed is and is not. Most tables here are the tests' own, over the shipped items.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Loot.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <tuple>
#include <variant>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

PW::ItemTables Items() { return {ShippedContent()->weapons, ShippedContent()->items}; }

std::string TableText(const std::string& id, const std::string& pools) { return R"({"version": 1, "id": ")" + id + R"(", "pools": [)" + pools + "]}"; }

// Tables read in order, each against those before it.
std::vector<PW::LootTable> Tables(const std::vector<std::string>& texts) {
    std::vector<PW::LootTable> tables;
    for (const std::string& text : texts) {
        std::string error;
        auto table = PW::ParseLootTable(text, Items(), tables, error);
        REQUIRE_MESSAGE(table.has_value(), error);
        tables.push_back(std::move(*table));
    }
    return tables;
}

// A gun with some of either ammunition, and a crate that may hold it (the declaration's example).
std::vector<PW::LootTable> CrateAndKit() {
    return Tables({TableText("gun_kit", R"({"rolls": [1, 1], "entries": [{"weight": 60, "item": "nailer_v2", "rounds": [4, 12]},
                                            {"weight": 40, "item": "patchwood_ak", "rounds": [10, 30]}]},
                                           {"rolls": [0, 2], "entries": [{"weight": 1, "item": "nail_ammo", "count": [15, 45]},
                                            {"weight": 1, "item": "rifle_ammo", "count": [15, 45]}]})"),
                   TableText("crate", R"({"rolls": [1, 3], "entries": [{"weight": 35, "item": "nail_ammo", "count": [15, 45]},
                                          {"weight": 30, "item": "rifle_ammo", "count": [15, 45]}, {"weight": 10, "table": "gun_kit"},
                                          {"weight": 5, "item": "pack_basic"}, {"weight": 20, "nothing": true}]})")});
}

// An item as (its id, rounds, count).
using Rolled = std::tuple<std::string, std::uint32_t, std::uint32_t>;
std::vector<Rolled> Named(const std::vector<PW::ItemInstance>& made) {
    std::vector<Rolled> named;
    for (const PW::ItemInstance& item : made) {
        named.emplace_back(ShippedContent()->items[item.item.definition].id, item.magazine ? item.magazine->rounds : 0, item.stack ? item.stack->count : 0);
    }
    return named;
}
std::vector<Rolled> Roll(const std::vector<PW::LootTable>& tables, const std::uint32_t table, const PW::LootKey& key) {
    return Named(PW::RollLoot(tables, Items(), table, key));
}

// The training arena's point that places from a table.
constexpr K::EntityId kLootPoint = PW::SceneEntity(208);

std::size_t Training() {
    const auto arena = ShippedContent()->FindArena("pvp_training_v1");
    REQUIRE(arena.has_value());
    return *arena;
}

std::unique_ptr<O::Product> TrainingMatch(const std::function<void(PW::WorldOptions&)>& adjust, std::shared_ptr<const PW::GameContent> content = ShippedContent()) {
    auto links = N::MemoryLink::Pair({});
    auto match = BuildMatch(std::move(content), std::make_shared<N::MemoryLink>(links.first), std::make_shared<PW::Seats>(),
                            [] { return N::NetTime{0}; }, Training(), {}, 60, Survival(), {}, {}, adjust);
    return match;
}

// The steps the loot point waits before it places again (the tests run a step a frame).
int Wait(K::World& world) {
    const PW::PickupPoint& point = *world.Get<PW::PickupPoint>(kLootPoint);
    REQUIRE(point.respawn.has_value());
    return static_cast<int>(sim::TicksFor(point.respawn->seconds, static_cast<std::uint64_t>(kStep)));
}

// The table the loot point places from, in the shipped content's order.
std::uint32_t PointTable() {
    const auto table = PW::FindLootTable(ShippedContent()->loot, "training_supply");
    REQUIRE(table.has_value());
    return *table;
}

// What the loot point placed (none: nothing lies there).
std::vector<Rolled> OnPoint(K::World& world) {
    const PW::PickupSlot* slot = world.Get<PW::PickupSlot>(kLootPoint);
    REQUIRE(slot != nullptr);
    if (slot->item == 0) return {};
    const PW::Magazine* magazine = world.Get<PW::Magazine>(slot->item);
    const PW::Stack* stack = world.Get<PW::Stack>(slot->item);
    return {{ShippedContent()->items[world.Get<PW::Item>(slot->item)->definition].id, magazine != nullptr ? magazine->rounds : 0,
             stack != nullptr ? stack->count : 0}};
}

} // namespace

TEST_CASE("world: loot: a table that says something wrong is refused, naming where") {
    const std::vector<PW::LootTable> before = CrateAndKit();
    const auto entry = [](const std::string& text) { return TableText("t", R"({"rolls": [1, 1], "entries": [)" + text + "]}"); };
    std::string error;
    REQUIRE_MESSAGE(PW::ParseLootTable(entry(R"({"weight": 1000000, "item": "nail_ammo", "count": [1, 60]}, {"weight": 1, "nothing": true})"), Items(), before, error)
                        .has_value(),
                    error);
    REQUIRE_MESSAGE(PW::ParseLootTable(entry(R"({"weight": 1, "item": "nailer_v2", "rounds": [0, 12]}, {"weight": 1, "table": "gun_kit"})"), Items(), before, error)
                        .has_value(),
                    error);
    // The bounds themselves are taken: 64 rolls, 64 items.
    const auto most = PW::ParseLootTable(TableText("t", R"({"rolls": [64, 64], "entries": [{"weight": 1, "item": "pack_basic"}]})"), Items(), before, error);
    REQUIRE_MESSAGE(most.has_value(), error);
    CHECK_MESSAGE(most->maxItems == 64, "[pvp-loot-max]");
    const std::string nails = R"("item": "nail_ammo", "count": [1, 2])";
    const std::vector<std::pair<std::string, std::string>> refused{
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": [1, 2]}, {"weight": 1, "item": "naler_v2"})"),
         "pools[0].entries[1].item 'naler_v2' is no item's id"},
        {entry(R"({"weight": 1, )" + nails + R"(, "nothing": true})"), "pools[0].entries[0] names 2 of item, table and nothing: exactly one"},
        {entry(R"({"weight": 1})"), "names 0 of item, table and nothing: exactly one"},
        {entry(R"({"weight": 0, )" + nails + "}"), "pools[0].entries[0].weight is not a whole number from 1 to 1000000"},
        {entry(R"({"weight": -1, )" + nails + "}"), "weight is not a whole number"},
        {entry(R"({"weight": 1.5, )" + nails + "}"), "weight is not a whole number"},
        {entry(R"({"weight": 1000001, )" + nails + "}"), "weight is not a whole number"},
        {entry("{" + nails + "}"), "missing member weight"},
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": [45, 15]})"), "pools[0].entries[0].count [45, 15]: the first is more than the second"},
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": 15})"), "pools[0].entries[0].count"},
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": [1]})"), "count is not [least, most]"},
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": [1, 2, 3]})"), "count is not [least, most]"},
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": [1, 4294967296]})"), "count is too large"},
        // The largest number of 32 bits is read, and refused for what the item takes.
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": [1, 4294967295]})"), "count is not from 1 to the item's stack"},
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": [1, 61]})"), "pools[0].entries[0]: count is not from 1 to the item's stack"},
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": [0, 5]})"), "count is not from 1 to the item's stack"},
        {entry(R"({"weight": 1, "item": "nail_ammo"})"), "pools[0].entries[0].count is missing"},
        {entry(R"({"weight": 1, "item": "nailer_v2", "rounds": [1, 13]})"), "more rounds than the magazine holds"},
        {entry(R"({"weight": 1, "item": "nailer_v2"})"), "pools[0].entries[0].rounds is missing"},
        {entry(R"({"weight": 1, "item": "nail_ammo", "count": [1, 2], "rounds": [0, 0]})"), "rounds for an item without a magazine"},
        {entry(R"({"weight": 1, "item": "pack_basic", "count": [1, 1]})"), "count for an item that does not stack"},
        {entry(R"({"weight": 1, "table": "gun_kit", "count": [1, 2]})"), "pools[0].entries[0].count goes with item, not with table"},
        {entry(R"({"weight": 1, "table": "rifles"})"), "pools[0].entries[0].table 'rifles' is not listed before this one in loot/loot.json"},
        {entry(R"({"weight": 1, "table": "t"})"), "table 't' is not listed before this one"},
        {entry(R"({"weight": 1, "nothing": false})"), "nothing is not true"},
        {entry(R"({"weight": 1, "chance": 2, )" + nails + "}"), "chance"},
        {entry(""), "pools[0].entries is empty"},
        {entry(R"({"weight": 1, "nothing": true})"), "never gives an item"},
        {TableText("t", ""), "pools is empty"},
        {TableText("t", R"({"rolls": [0, 65], "entries": [{"weight": 1, )" + nails + "}]}"), "pools[0].rolls is not 0 to 64"},
        // Nothing but nothing, 65 times: the rolls are counted, not only the items.
        {TableText("t", R"({"rolls": [1, 1], "entries": [{"weight": 1, )" + nails + R"(}]}, {"rolls": [65, 65], "entries": [{"weight": 1, "nothing": true}]})"),
         "pools[1].rolls is not 0 to 64"},
        {TableText("t", R"({"rolls": [2, 1], "entries": [{"weight": 1, )" + nails + "}]}"), "pools[0].rolls [2, 1]: the first is more than the second"},
        {TableText("t", R"({"rolls": [0, 40], "entries": [{"weight": 1, )" + nails + R"(}]}, {"rolls": [0, 40], "entries": [{"weight": 1, )" + nails + "}]}"),
         "can give 80 items; at most 64"},
        {TableText("t", R"({"rolls": [0, 30], "entries": [{"weight": 1, "table": "gun_kit"}]})"), "can give 90 items; at most 64"},
        {TableText("crate", R"({"rolls": [1, 1], "entries": [{"weight": 1, )" + nails + "}]}"), "another loot table has the id 'crate'"},
        {TableText("", R"({"rolls": [1, 1], "entries": [{"weight": 1, )" + nails + "}]}"), "id is 1 to 64 bytes"},
        {R"({"version": 2, "id": "t", "pools": []})", "unsupported version"},
    };
    for (const auto& [text, named] : refused) {
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(PW::ParseLootTable(text, Items(), before, error).has_value(), "[pvp-loot-read] refused: " << named);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-loot-read] '" << error << "' names '" << named << "'");
    }
}

TEST_CASE("world: loot: the content reads its tables, and a wrong one stops it, naming the file") {
    CHECK_MESSAGE(!ContentAsShipped()->loot.empty(), "[pvp-loot-shipped] the shipped tables read");
    ContentFolder folder;
    std::string error;
    folder.Write("loot/training_supply.json", TableText("training_supply", R"({"rolls": [1, 1], "entries": [{"weight": 1, "item": "ghost"}]})"));
    CHECK_FALSE(PW::LoadGameContent(folder.root.string(), error).has_value());
    CHECK_MESSAGE(error.find("loot/training_supply.json: pools[0].entries[0].item 'ghost' is no item's id") != std::string::npos, "[pvp-loot-file] " << error);
    // A file listed twice is two tables of one id.
    folder.Write("loot/training_supply.json", TableText("training_supply", R"({"rolls": [1, 1], "entries": [{"weight": 1, "item": "pack_basic"}]})"));
    folder.Write("loot/loot.json", R"({"version": 1, "tables": ["training_supply.json", "training_supply.json"]})");
    CHECK_FALSE(PW::LoadGameContent(folder.root.string(), error).has_value());
    CHECK_MESSAGE(error.find("another loot table has the id 'training_supply'") != std::string::npos, "[pvp-loot-file] " << error);
    folder.Write("loot/loot.json", R"({"version": 1, "tables": []})");
    CHECK_FALSE(PW::LoadGameContent(folder.root.string(), error).has_value());
    CHECK_MESSAGE(error.find("loot/loot.json: the list names no loot table") != std::string::npos, "[pvp-loot-file] " << error);
}

TEST_CASE("world: loot: a key gives the same items on every platform") {
    // The expected items are another program's (the declaration's roll written again in Python), not this one's output.
    const std::vector<PW::LootTable> tables = CrateAndKit();
    const auto roll = [&](const std::uint64_t seed, const std::uint8_t source, const std::uint64_t id, const std::uint64_t rolled) {
        return Roll(tables, 1, {seed, static_cast<PW::LootSource>(source), id, rolled});
    };
    using Made = std::vector<Rolled>;
    CHECK_MESSAGE((roll(1, 1, 3'100'201, 0) == Made{{"rifle_ammo", 0, 42}, {"pack_basic", 0, 0}, {"rifle_ammo", 0, 20}}), "[pvp-loot-fixed] a key");
    CHECK_MESSAGE((roll(1, 1, 3'100'201, 1) == Made{{"rifle_ammo", 0, 42}}), "[pvp-loot-key-rolled] its next time");
    CHECK_MESSAGE((roll(1, 1, 3'100'202, 0) == Made{{"nailer_v2", 4, 0}}), "[pvp-loot-key-id] another source");
    CHECK_MESSAGE((roll(2, 1, 3'100'201, 0) == Made{{"nail_ammo", 0, 34}}), "[pvp-loot-key-seed] another seed");
    CHECK_MESSAGE((roll(1, 2, 3'100'201, 0) == Made{{"nail_ammo", 0, 16}, {"rifle_ammo", 0, 26}, {"pack_basic", 0, 0}}),
                  "[pvp-loot-key-source] another kind of source");
    CHECK_MESSAGE((roll(0xfedc'ba98'7654'3210ULL, 1, 3'100'201, 7) == Made{{"nail_ammo", 0, 16}, {"nail_ammo", 0, 37}}), "[pvp-loot-fixed] a large seed");
    CHECK_MESSAGE((roll(6, 1, 3'100'201, 0) == Made{{"nailer_v2", 12, 0}, {"rifle_ammo", 0, 26}, {"nailer_v2", 10, 0}, {"nail_ammo", 0, 26}}),
                  "[pvp-loot-fixed] the kit twice, whole each time");
    CHECK_MESSAGE(PW::LootSeedOf(1, 0) == 0x0547'6ca1'252d'dc91ULL, "[pvp-loot-seed-of] the first World");
    CHECK_MESSAGE(PW::LootSeedOf(1, 1) == 0xe64c'a598'1a3e'9270ULL, "[pvp-loot-seed-of] the next one");
    CHECK_MESSAGE(PW::LootSeedOf(2, 0) == 0x5445'8269'3842'f4d2ULL, "[pvp-loot-seed-of] another match");
}

TEST_CASE("world: loot: each entry comes as often as its weight says, and every range to both its ends") {
    const std::vector<PW::LootTable> tables = Tables({TableText("one", R"({"rolls": [1, 1], "entries": [{"weight": 1, "nothing": true},
        {"weight": 3, "item": "nail_ammo", "count": [15, 20]}, {"weight": 6, "item": "nailer_v2", "rounds": [0, 3]}]})"),
                                                      TableText("rolls", R"({"rolls": [2, 5], "entries": [{"weight": 1, "item": "pack_basic"}]})")});
    constexpr int kRolls = 100'000;
    std::map<std::string, int> times;
    std::map<std::uint32_t, int> counts;
    std::map<std::uint32_t, int> rounds;
    std::map<std::size_t, int> rolls;
    for (int i = 0; i < kRolls; ++i) {
        const PW::LootKey key{11, PW::LootSource::PickupPoint, 1, static_cast<std::uint64_t>(i)};
        const std::vector<Rolled> made = Roll(tables, 0, key);
        REQUIRE(made.size() <= 1);
        const auto [id, magazine, stack] = made.empty() ? Rolled{"nothing", 0, 0} : made.front();
        ++times[id];
        if (id == "nail_ammo") ++counts[stack];
        if (id == "nailer_v2") ++rounds[magazine];
        ++rolls[Roll(tables, 1, key).size()];
    }
    // The seed is fixed, so this holds always or never: five standard deviations of a count of independent rolls.
    const auto asExpected = [](const int found, const int of, const double chance) {
        return std::abs(found - of * chance) < 5.0 * std::sqrt(of * chance * (1.0 - chance));
    };
    CHECK_MESSAGE(asExpected(times["nothing"], kRolls, 0.1), "[pvp-loot-weight] nothing: " << times["nothing"]);
    CHECK_MESSAGE(asExpected(times["nail_ammo"], kRolls, 0.3), "[pvp-loot-weight] nails: " << times["nail_ammo"]);
    CHECK_MESSAGE(asExpected(times["nailer_v2"], kRolls, 0.6), "[pvp-loot-weight] the Nailer: " << times["nailer_v2"]);
    const auto even = [&](const auto& found, const std::size_t least, const std::size_t most, const int of, const std::string& what) {
        CAPTURE(what);
        CHECK_MESSAGE(found.size() == most - least + 1, "[pvp-loot-range] every number, none outside");
        CHECK_MESSAGE((found.begin()->first == least && found.rbegin()->first == most), "[pvp-loot-range] from the least to the most");
        for (const auto& [number, seen] : found) CHECK_MESSAGE(asExpected(seen, of, 1.0 / static_cast<double>(most - least + 1)), "[pvp-loot-range] " << number << ": " << seen);
    };
    even(counts, 15, 20, times["nail_ammo"], "count");
    even(rounds, 0, 3, times["nailer_v2"], "rounds");
    even(rolls, 2, 5, kRolls, "rolls");
}

TEST_CASE("world: loot: every pool is rolled, a named table whole, and maxItems is the most that comes") {
    const std::vector<PW::LootTable> tables =
        Tables({TableText("pair", R"({"rolls": [1, 1], "entries": [{"weight": 1, "item": "nailer_v2", "rounds": [1, 1]}]},
                                     {"rolls": [1, 1], "entries": [{"weight": 1, "item": "nail_ammo", "count": [5, 5]}]})"),
                TableText("mixed", R"({"rolls": [0, 2], "entries": [{"weight": 1, "table": "pair"}, {"weight": 1, "item": "pack_basic"}]},
                                      {"rolls": [1, 1], "entries": [{"weight": 1, "item": "rifle_ammo", "count": [9, 9]}, {"weight": 1, "nothing": true}]},
                                      {"rolls": [3, 3], "entries": [{"weight": 1, "nothing": true}]})")});
    CHECK_MESSAGE((Roll(tables, 0, {}) == std::vector<Rolled>{{"nailer_v2", 1, 0}, {"nail_ammo", 0, 5}}), "[pvp-loot-pools] both pools, in order");
    CHECK_MESSAGE(tables[0].maxItems == 2, "[pvp-loot-max]");
    CHECK_MESSAGE(tables[1].maxItems == 5, "[pvp-loot-max]");
    std::size_t most = 0;
    std::size_t least = std::numeric_limits<std::size_t>::max();
    for (std::uint64_t i = 0; i < 2'000; ++i) {
        const std::vector<Rolled> made = Roll(tables, 1, {3, PW::LootSource::PickupPoint, 1, i});
        most = std::max(most, made.size());
        least = std::min(least, made.size());
        const auto of = [&](const char* id) { return std::count_if(made.begin(), made.end(), [&](const Rolled& item) { return std::get<0>(item) == id; }); };
        CHECK_MESSAGE(of("nailer_v2") == of("nail_ammo"), "[pvp-loot-nested] the named table comes whole");
    }
    CHECK_MESSAGE(most == tables[1].maxItems, "[pvp-loot-max] the most that came");
    CHECK_MESSAGE(least == 0, "[pvp-loot-max] and nothing at all");
}

TEST_CASE("world: loot: the rules digest follows every value of a table") {
    const PW::GameContent& content = *ShippedContent();
    const PW::RuleTables rules = MatchTables(content);
    const auto digest = [&](const std::vector<PW::LootTable>& loot) { return PW::RulesDigest(rules, content.weapons, content.items, loot, content.effects); };
    const std::vector<PW::LootTable> base = CrateAndKit();
    REQUIRE(digest(base) == digest(CrateAndKit()));
    CHECK_MESSAGE(digest(content.loot) == content.RulesOf(PW::WorldEnd::Match, 0, 0).digest, "[pvp-loot-digest] the World's rules have the content's tables");
    const auto changed = [&](const std::string& what, const auto& change) {
        std::vector<PW::LootTable> loot = base;
        change(loot);
        CHECK_MESSAGE(digest(loot) != digest(base), "[pvp-loot-digest] " << what);
    };
    changed("a weight", [](auto& loot) { ++loot[1].pools[0].entries[0].weight; });
    changed("the least of a count", [](auto& loot) { ++std::get<PW::LootItem>(loot[1].pools[0].entries[0].gives).count.least; });
    changed("the most of a count", [](auto& loot) { ++std::get<PW::LootItem>(loot[1].pools[0].entries[0].gives).count.most; });
    changed("the least rounds", [](auto& loot) { ++std::get<PW::LootItem>(loot[0].pools[0].entries[0].gives).rounds.least; });
    changed("the most rounds", [](auto& loot) { --std::get<PW::LootItem>(loot[0].pools[0].entries[0].gives).rounds.most; });
    changed("an item", [](auto& loot) { std::get<PW::LootItem>(loot[1].pools[0].entries[0].gives).definition = 3; });
    changed("the least rolls", [](auto& loot) { ++loot[1].pools[0].rolls.least; });
    changed("the most rolls", [](auto& loot) { ++loot[1].pools[0].rolls.most; });
    changed("a named table", [](auto& loot) { std::get<PW::LootTableRef>(loot[1].pools[0].entries[2].gives).table = 1; });
    changed("a named table for nothing", [](auto& loot) { loot[1].pools[0].entries[2].gives = PW::LootNothing{}; });
    changed("an entry fewer", [](auto& loot) { loot[1].pools[0].entries.pop_back(); });
    changed("a pool fewer", [](auto& loot) { loot[0].pools.pop_back(); });
    changed("an id", [](auto& loot) { loot[0].id = "kit"; });
    changed("a table fewer", [](auto& loot) { loot.pop_back(); });
}

TEST_CASE("world: loot: the seed stays at the Match: nothing a Client is told differs with it, and a Client's World has none") {
    const auto seeded = [](const std::uint64_t seed) {
        return [seed](PW::WorldOptions& options) {
            options.matchId = 5;
            options.lootSeed = seed;
        };
    };
    Session one(1, 4, Training(), ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {}, {}, seeded(0x5eed'0001ULL));
    Session two(1, 4, Training(), ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {}, {}, seeded(0x5eed'0002ULL));
    one.Frames(60);
    two.Frames(60);
    REQUIRE(one.Match().Resource<PW::LootSeed>()->value == PW::LootSeedOf(0x5eed'0001ULL, 0));
    REQUIRE(OnPoint(one.Match()) != OnPoint(two.Match()));
    // MatchInfo is all the Match says of itself.
    CHECK_MESSAGE(*one.Match().Resource<PW::MatchInfo>() == *two.Match().Resource<PW::MatchInfo>(), "[pvp-loot-seed-told] the Match's word is the same");
    CHECK_MESSAGE(*one.Client(0).Resource<PW::MatchInfo>() == *two.Client(0).Resource<PW::MatchInfo>(), "[pvp-loot-seed-told] and what a Client has of it");
    CHECK_MESSAGE(one.Client(0).Resource<PW::LootSeed>()->value == 0, "[pvp-loot-seed-client] a Client's World has no seed");
    // Also when its program gives one by mistake.
    auto links = N::MemoryLink::Pair({});
    auto client = BuildClient(ShippedContent(), std::make_shared<N::MemoryLink>(links.second), 1, [] { return N::NetTime{0}; }, Training(), Survival(), {}, 0,
                              [](PW::WorldOptions& options) { options.lootSeed = 7; });
    CHECK_MESSAGE(GameWorld(*client).Resource<PW::LootSeed>()->value == 0, "[pvp-loot-seed-client] a Client's World has no seed");
}

TEST_CASE("world: loot: one seed gives one match its loot again; each World the Match moves on to has its own") {
    const auto seeded = [](const std::uint64_t seed) { return [seed](PW::WorldOptions& options) { options.lootSeed = seed; }; };
    const auto placed = [&](const std::uint64_t seed) {
        auto match = TrainingMatch(seeded(seed));
        for (int i = 0; i < 3; ++i) REQUIRE(static_cast<bool>(match->RunFrame()));
        return OnPoint(GameWorld(*match));
    };
    std::set<std::vector<Rolled>> different;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        const std::vector<Rolled> first = placed(seed);
        REQUIRE(first.size() == 1);
        CHECK_MESSAGE(placed(seed) == first, "[pvp-loot-again] seed " << seed);
        different.insert(first);
    }
    CHECK_MESSAGE(different.size() > 1, "[pvp-loot-again] another seed, other loot");

    // An expedition of the training arena alone, which goes round to it again.
    const auto training = ShippedContent()->FindStage("training");
    REQUIRE(training.has_value());
    const auto [content, expedition] = WithExpedition(ShippedContent(), {Leg{Training(), *training}});
    auto progress = std::make_shared<PW::ExpeditionProgress>(PW::ExpeditionProgress{expedition, 0, {}});
    auto match = TrainingMatch(
        [progress](PW::WorldOptions& options) {
            options.lootSeed = 9;
            options.expedition = progress;
        },
        content);
    CHECK_MESSAGE(GameWorld(*match).Resource<PW::LootSeed>()->value == PW::LootSeedOf(9, 0), "[pvp-loot-moves] the first World");
    for (std::uint64_t moves = 1; moves <= 2; ++moves) {
        GameWorld(*match).ResourceMut<PW::NextLeg>()->due = true;
        const auto moved = PW::MoveOnToNextLeg(*match, *progress);
        REQUIRE(static_cast<bool>(moved));
        REQUIRE(*moved);
        CHECK(progress->leg == 0);
        CHECK_MESSAGE(GameWorld(*match).Resource<PW::LootSeed>()->value == PW::LootSeedOf(9, moves), "[pvp-loot-moves] the same leg, " << moves << " times on");
    }
}

TEST_CASE("world: loot: a pickup point places what its table's roll gives, rolled again each time") {
    auto match = TrainingMatch([](PW::WorldOptions& options) { options.lootSeed = 21; });
    K::World& world = GameWorld(*match);
    const auto run = [&](const int frames) {
        for (int i = 0; i < frames; ++i) REQUIRE(static_cast<bool>(match->RunFrame()));
    };
    const int wait = Wait(world);
    const auto rolled = [&](const std::uint64_t times) { return Roll(ShippedContent()->loot, PointTable(), {PW::LootSeedOf(21, 0), PW::LootSource::PickupPoint, kLootPoint, times}); };
    run(3);
    std::set<std::vector<Rolled>> different;
    for (std::uint64_t times = 0; times < 4; ++times) {
        CAPTURE(times);
        const std::vector<Rolled> lying = OnPoint(world);
        CHECK_MESSAGE(lying == rolled(times), "[pvp-loot-point] the roll of this time");
        different.insert(lying);
        REQUIRE(lying.size() == 1);
        world.Despawn(world.Get<PW::PickupSlot>(kLootPoint)->item);
        run(wait - 30);
        CHECK_MESSAGE(OnPoint(world).empty(), "[pvp-loot-point] not before its seconds");
        run(60);
    }
    CHECK_MESSAGE(different.size() > 1, "[pvp-loot-point] not the same each time");
}

TEST_CASE("world: loot: a pickup point's roll that gives nothing passes its turn") {
    // The training arena's table: nothing nine times in ten.
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    const std::uint32_t table = PointTable();
    content->loot[table] =
        Tables({TableText("training_supply", R"({"rolls": [1, 1], "entries": [{"weight": 9, "nothing": true}, {"weight": 1, "item": "pack_basic"}]})")}).front();
    constexpr std::uint64_t kSeed = 7;
    const auto gives = [&](const std::uint64_t times) { return !Roll(content->loot, table, {PW::LootSeedOf(kSeed, 0), PW::LootSource::PickupPoint, kLootPoint, times}).empty(); };
    std::uint64_t first = 0;
    while (!gives(first)) ++first;
    REQUIRE(first >= 1);
    REQUIRE(first <= 4);
    auto match = TrainingMatch([](PW::WorldOptions& options) { options.lootSeed = kSeed; }, content);
    K::World& world = GameWorld(*match);
    const int wait = Wait(world);
    int frames = 0;
    while (OnPoint(world).empty() && frames < wait * 6) {
        REQUIRE(static_cast<bool>(match->RunFrame()));
        ++frames;
    }
    const PW::PickupSlot& slot = *world.Get<PW::PickupSlot>(kLootPoint);
    CHECK_MESSAGE(slot.turns == first + 1, "[pvp-loot-point-empty] a roll each turn until one gives an item");
    CHECK_MESSAGE(std::abs(frames - static_cast<int>(first) * wait) <= 5, "[pvp-loot-point-empty] its seconds between them: " << frames << " frames, " << first << " empty");

    // Without a respawn an empty roll is the point's one.
    auto once = TrainingMatch([](PW::WorldOptions& options) { options.lootSeed = kSeed; }, content);
    GameWorld(*once).GetMut<PW::PickupPoint>(kLootPoint)->respawn.reset();
    for (int i = 0; i < wait * 3 / 2; ++i) REQUIRE(static_cast<bool>(once->RunFrame()));
    CHECK_MESSAGE(GameWorld(*once).Get<PW::PickupSlot>(kLootPoint)->turns == 1, "[pvp-loot-point-once] once a match");
}

// No file can say these (the reader finds the index), but a point is a component anything may make.
TEST_CASE("world: loot: a pickup point whose index is one past the items or the tables stops its step") {
    const std::vector<std::pair<std::variant<PW::PickupContent, PW::PickupLoot>, std::string>> past{
        {PW::PickupContent{static_cast<std::uint32_t>(ShippedContent()->items.size())}, "no item has this index"},
        {PW::PickupLoot{static_cast<std::uint32_t>(ShippedContent()->loot.size())}, "no loot table has this index"},
    };
    for (const auto& [content, reason] : past) {
        auto match = TrainingMatch([](PW::WorldOptions&) {});
        GameWorld(*match).GetMut<PW::PickupPoint>(kLootPoint)->content = content;
        std::string said;
        for (int i = 0; i < 3 && said.empty(); ++i) {
            if (auto ran = match->RunFrame(); !ran) said = GYO::Engine::Base::Describe(ran.error());
        }
        CHECK_MESSAGE(said.find(reason) != std::string::npos, "[pvp-loot-point-index] " << reason << ": " << said);
    }
}

TEST_CASE("world: loot: a pickup point names a table that gives at most one item") {
    const std::vector<PW::LootTable> loot = CrateAndKit();
    std::vector<PW::LootTable> with = loot;
    std::string error;
    auto one = PW::ParseLootTable(TableText("one", R"({"rolls": [0, 1], "entries": [{"weight": 1, "item": "pack_basic"}]})"), Items(), loot, error);
    REQUIRE_MESSAGE(one.has_value(), error);
    with.push_back(std::move(*one));
    auto two = PW::ParseLootTable(TableText("two", R"({"rolls": [0, 2], "entries": [{"weight": 1, "item": "pack_basic"}]})"), Items(), loot, error);
    REQUIRE_MESSAGE(two.has_value(), error);
    with.push_back(std::move(*two));
    const auto read = [&](const std::string& what) {
        const std::string text = R"({"version": 1, "id": "s", "objects": [{"id": 208, "set": "pickups", "data": {"at": [1, 0, 1], "yaw": 0, "content": )" + what + "}}]}";
        return PW::ParseScene(text, PW::SceneKinds(), PW::SceneTables{Items(), with, {}}, error);
    };
    const auto digest = [&](const std::string& what) {
        const auto scene = read(what);
        REQUIRE_MESSAGE(scene.has_value(), error);
        return PW::SceneDigest(*scene);
    };
    REQUIRE_MESSAGE(read(R"({"table": "one"})").has_value(), "[pvp-loot-point-read] " << error);
    PW::LootTable other = with[loot.size()];  // "one" under another id
    other.id = "other";
    with.push_back(std::move(other));
    CHECK_MESSAGE(digest(R"({"table": "one"})") != digest(R"({"table": "other"})"), "[pvp-loot-point-digest] which table a point names");
    CHECK_MESSAGE(digest(R"({"table": "one"})") != digest(R"({"item": "pack_basic"})"), "[pvp-loot-point-digest] a table and an item");
    for (const auto& [what, named] : std::vector<std::pair<std::string, std::string>>{
             {R"({"table": "crate"})", "content.table 'crate' can give 9 items: a pickup point places one"},
             {R"({"table": "two"})", "content.table 'two' can give 2 items: a pickup point places one"},
             {R"({"table": "three"})", "content.table 'three' is no loot table's id"},
             {R"({"table": "one", "item": "pack_basic"})", "item"},
             {R"({"table": "one", "count": 1})", "count"},
         }) {
        CAPTURE(what);
        CHECK_FALSE_MESSAGE(read(what).has_value(), "[pvp-loot-point-read] refused");
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-loot-point-read] '" << error << "' names '" << named << "'");
    }
}

// The shipped quest asks for them (assets/object_fps_pvp/quests/lost_papers): without a place they come from it cannot be done.
TEST_CASE("world: loot: the shipped common crate gives the case files the quests ask for") {
    const auto content = ContentAsShipped();
    const auto table = PW::FindLootTable(content->loot, "crate_common");
    REQUIRE(table.has_value());
    int crates = 0;
    for (std::uint64_t id = 0; id < 1'000; ++id) {
        const auto made = PW::RollLoot(content->loot, {content->weapons, content->items}, *table, {11, PW::LootSource::PickupPoint, id, 0});
        crates += std::ranges::any_of(made, [&](const PW::ItemInstance& item) { return content->items[item.item.definition].id == "case_file"; }) ? 1 : 0;
    }
    CHECK_MESSAGE((crates > 100 && crates < 300), "[qb-loot] of 1000 crates of one to three rolls, one in ten each: " << crates);
}
