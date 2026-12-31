// What a monster leaves when it dies (world/MonsterLoot.hpp; pvp-monster-loot declaration L3 to L12), from outside: a
// corpse or things on the ground, once, the roll of its place and turn; what becomes of them; who sees them; and when
// they go. The kind, its tables and its spawn are the tests' own.
#include <doctest/doctest.h>

#include "MonsterTestSupport.hpp"
#include "SearchTestSupport.hpp"

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/world/Containers.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "object_fps_pvp/world/MonsterLoot.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace C = object_fps_pvp::character;
namespace sim = object_fps_pvp::sim;

constexpr std::uint32_t kSlots = 5;
const std::string kBeast = CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1},
    "health": {"maximum_hp": 25, "parts": [{"name": "body", "permille": 1000}]},
    "remains_seconds": 0.5, "corpse_slots": 5, "corpse_name": {"line": "character.beast.corpse_name", "text": "獣の死体"}, "blocks": {"body": [0.2, 0.2, 0.3]}})";
const std::string kBeastHits = R"({"version": 2, "shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.5, 0.75, 0.5]}]})";
// Always nails, a pack and a gun with 7 rounds, in this order.
const std::string kKnown = R"({"version": 1, "id": "known", "pools": [
    {"rolls": [1, 1], "entries": [{"weight": 1, "item": "nail_ammo", "count": [25, 25]}]},
    {"rolls": [1, 1], "entries": [{"weight": 1, "item": "pack_basic"}]},
    {"rolls": [1, 1], "entries": [{"weight": 1, "item": "nailer_v2", "rounds": [7, 7]}]}]})";
const std::string kVaried = R"({"version": 1, "id": "varied", "pools": [{"rolls": [2, 4], "entries": [
    {"weight": 5, "item": "nail_ammo", "count": [2, 60]}, {"weight": 4, "item": "rifle_ammo", "count": [2, 60]}, {"weight": 1, "nothing": true}]}]})";
// Nothing, but for one roll in a million.
const std::string kBare = R"({"version": 1, "id": "bare", "pools": [{"rolls": [1, 1], "entries": [
    {"weight": 1000000, "nothing": true}, {"weight": 1, "item": "nail_ammo", "count": [1, 1]}]}]})";

const PW::GameContent& Beasts() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        folder.Kind("beast", kBeast, kBeastHits);
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "beast"]})");
        for (const auto& [name, text] : {std::pair{"known", kKnown}, std::pair{"varied", kVaried}, std::pair{"bare", kBare}}) {
            folder.Write(std::string("loot/") + name + ".json", text);
        }
        folder.Write("loot/loot.json", R"({"version": 1, "tables": ["known.json", "varied.json", "bare.json"]})");
        folder.Write("spawns/beast.json", R"({"version": 3, "id": "beast", "character": "beast"})");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["beast.json"]})");
        folder.BareArena();
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        return std::move(*loaded);
    }();
    return content;
}

constexpr Math::Vec3 kStand{5.0F, 0.0F, 9.0F};
// Beside what one that stood at kStand left there (it fell backwards, away from here).
constexpr Math::Vec3 kBeside{5.0F, 0.0F, 8.0F};
const std::string kOne = Point(701, "beast", kStand, kHalfTurn);

// The arena with the points, what comes leaving this (nullopt: nothing).
std::shared_ptr<PW::GameContent> Leaving(const std::string& table, const std::optional<double> seconds, const std::string& points = kOne,
                                         const PW::LootPlace to = PW::LootPlace::Corpse) {
    PW::GameContent content = Beasts();
    const auto index = PW::FindLootTable(content.loot, table);
    REQUIRE(index.has_value());
    content.monsterSpawns.front().loot = PW::MonsterLoot{.table = *index, .to = to, .seconds = seconds};
    return Furnished(content, points);
}

std::vector<Lying> Rolled(K::World& world, const std::string& table, const PW::LootKey& key) {
    return RolledFrom(world, *PW::FindLootTable(world.Resource<PW::GameRules>()->loot, table), key);
}
PW::LootKey KeyOf(K::World& world, const std::uint32_t point, const std::uint64_t turn) {
    return {world.Resource<PW::LootSeed>()->value, PW::LootSource::Monster, PW::SceneEntity(point), turn};
}

K::EntityId OutOf(K::World& world, const std::uint32_t point = 701) {
    const PW::MonsterSlot* slot = world.Get<PW::MonsterSlot>(PW::SceneEntity(point));
    REQUIRE(slot != nullptr);
    return world.Alive(slot->monster) ? slot->monster : K::EntityId{0};
}
// Dead as no shot leaves it: its state alone says so.
void Slay(K::World& world, const K::EntityId monster) {
    REQUIRE(monster != 0);
    *world.GetMut<PW::MonsterHealth>(monster) = PW::MonsterHealth{.hp = 0, .deathTick = TickOf(world)};
}

struct LootMatch : SearchMatch {
    explicit LootMatch(std::shared_ptr<const PW::GameContent> content, const std::uint64_t seed = 7) : SearchMatch(std::move(content)) {
        World().ResourceMut<PW::LootSeed>()->value = seed;
    }
    std::vector<K::EntityId> Corpses() {
        std::vector<K::EntityId> corpses = World().Keys<PW::Corpse>();
        std::sort(corpses.begin(), corpses.end());
        return corpses;
    }
    // The next of a point, dead: its corpse.
    K::EntityId Fell(const std::uint32_t point = 701) {
        for (int i = 0; i < 2'000 && (OutOf(World(), point) == 0 || !World().Get<PW::MonsterHealth>(OutOf(World(), point))->Alive()); ++i) Run(1);
        const K::EntityId monster = OutOf(World(), point);
        Slay(World(), monster);
        Run(1);
        for (const K::EntityId corpse : Corpses()) {
            if (World().Get<PW::Corpse>(corpse)->of == monster) return corpse;
        }
        FAIL("it left no corpse");
        return 0;
    }
    std::uint64_t GoneTick(const K::EntityId left) {
        const PW::MonsterRemains* remains = World().Get<PW::MonsterRemains>(left);
        REQUIRE(remains != nullptr);
        return remains->goneTick;
    }
    void RunTo(const std::uint64_t tick) {
        while (TickOf(World()) < tick) Run(1);
    }
    // E at the corpse, and on until nothing in it waits to be revealed.
    void SearchWhole(const K::EntityId player, const K::EntityId corpse) {
        UseCorpse(player, corpse);
        REQUIRE(SearchOf(player).holder == corpse);
        for (int i = 0; i < 40 && SearchOf(player).next != 0; ++i) UntilRevealed(player);
        REQUIRE(RevealedTo(player).Done(corpse));
    }
    void Stand(const K::EntityId player, const Math::Vec3 at) { World().GetMut<PW::PlayerBody>(player)->feet = at; }
};
} // namespace

TEST_CASE("world: monster loot: one shot dead leaves one corpse under it, its table's roll in the slots from the first, and leaves no more") {
    LootMatch match(Leaving("known", 60.0));
    K::World& world = match.World();
    const K::EntityId shooter = match.Carrying({Entry("nailer_v2", "primary", 12, 0)}, {5.0F, 0.0F, 4.0F});
    *world.GetMut<PW::ActiveItem>(shooter) = PW::ActiveItem::Holding(kPrimary);
    const K::EntityId monster = OutOf(world);
    REQUIRE(monster != 0U);
    world.GetMut<PW::MonsterBody>(monster)->feet.y = 0.3F;  // (not on the floor)
    const PW::PlayerInput look = match.LookAtPoint(shooter, {5.0F, 0.8F, 8.6F});
    const auto shoot = [&](const int wait) {
        match.Steer(shooter, look);
        match.Run(wait);
        PW::PlayerInput press = look;
        press.Press(PW::kPressFire, true);
        match.Steer(shooter, press);
        match.Run(1);
        match.Steer(shooter, look);
    };
    shoot(60);
    REQUIRE_MESSAGE(!world.Get<PW::MonsterHealth>(monster)->Alive(), "the shot killed it");
    REQUIRE_MESSAGE(match.Corpses().size() == 1U, "[ml-corpse] in the step it died");
    const K::EntityId corpse = match.Corpses().front();
    const PW::Corpse left = *world.Get<PW::Corpse>(corpse);
    CHECK_MESSAGE(left.of == monster, "[ml-corpse] whose");
    CHECK_MESSAGE(left.character == world.Get<PW::CharacterKindId>(monster)->value, "[ml-corpse] its kind");
    CHECK_MESSAGE(left.user == 0U, "[ml-corpse] nobody's");
    CHECK_MESSAGE(left.tick == world.Get<PW::MonsterHealth>(monster)->deathTick, "[ml-corpse] when");
    CHECK_MESSAGE(Math::Length(left.at - kStand) < 1e-3F, "[ml-corpse] on the floor under it: " << At(left.at));
    CHECK_MESSAGE(left.yaw == world.Get<PW::MonsterBody>(monster)->yaw, "[ml-corpse] as it stood");
    const std::vector<Lying> lying = In(world, corpse);
    CHECK_MESSAGE((lying == std::vector<Lying>{{1, match.nails, 0, 25}, {2, match.pack, 0, 0}, {3, match.gun, 7, 0}}), "[ml-corpse-items]");
    CHECK_MESSAGE(world.Get<PW::WeaponTiming>(SlotOf(world, corpse, 3)) != nullptr, "[ml-corpse-items] a gun that can fire");
    match.Run(1);
    REQUIRE(world.Get<PW::Container>(corpse) != nullptr);
    CHECK_MESSAGE(PW::SlotsOf(*world.Resource<PW::GameRules>(), *world.Get<PW::Container>(corpse)).size() == kSlots, "[ml-corpse-slots] its kind's");
    CHECK_MESSAGE(*world.Get<PW::DisplayName>(corpse) == PW::DisplayName{PW::OwnName{"獣の死体"}}, "[ml-corpse-slots] its name");
    // Shot at again while its body is there, and gone.
    const std::uint32_t rounds = world.Get<PW::Magazine>(match.InSlot(shooter, kPrimary))->rounds;
    shoot(14);
    REQUIRE(world.Alive(monster));
    REQUIRE_MESSAGE(world.Get<PW::Magazine>(match.InSlot(shooter, kPrimary))->rounds < rounds, "the second shot was fired");
    match.Run(static_cast<int>(Ticks(1.0)));
    REQUIRE(!world.Alive(monster));
    CHECK_MESSAGE(match.Corpses() == std::vector<K::EntityId>{corpse}, "[ml-once]");
    CHECK_MESSAGE(In(world, corpse) == lying, "[ml-once] as it was");
}

TEST_CASE("world: monster loot: two that die in one step each leave their corpse in it") {
    LootMatch match(Leaving("known", 60.0, kOne + ", " + Point(702, "beast", {12.0F, 0.0F, 9.0F}, 0.0F)));
    std::set<K::EntityId> died;
    for (const std::uint32_t point : {701U, 702U}) {
        died.insert(OutOf(match.World(), point));
        Slay(match.World(), OutOf(match.World(), point));
    }
    match.Run(1);
    std::set<K::EntityId> left;
    for (const K::EntityId corpse : match.Corpses()) {
        left.insert(match.World().Get<PW::Corpse>(corpse)->of);
        CHECK_MESSAGE(In(match.World(), corpse).size() == 3U, "[ml-both] with what is in it");
    }
    CHECK_MESSAGE(left == died, "[ml-both] in the step they died");
}

TEST_CASE("world: monster loot: an empty roll leaves an empty corpse; a spawn without loot leaves none") {
    LootMatch bare(Leaving("bare", 60.0));
    const K::EntityId corpse = bare.Fell();
    CHECK_MESSAGE(In(bare.World(), corpse).empty(), "[ml-empty]");
    bare.Run(2);
    const K::EntityId player = bare.Carrying({}, kBeside);
    bare.SearchWhole(player, corpse);
    CHECK_MESSAGE(bare.RevealedTo(player).items.empty(), "[ml-empty] searched, and nothing in it");
    LootMatch none(Furnished(Beasts(), kOne));
    Slay(none.World(), OutOf(none.World()));
    none.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(none.World().Keys<PW::MonsterBody>().empty(), "it is gone");
    CHECK_MESSAGE((none.Corpses().empty() && none.World().Keys<PW::Item>().empty()), "[ml-none]");
}

TEST_CASE("world: monster loot: the n-th of a point leaves the same whenever it dies and whoever dies before; another seed, turn or source does not") {
    const std::string points = Point(701, "beast", kStand, 0.0F, RespawnAfter(0.6)) + ", " + Point(702, "beast", {12.0F, 0.0F, 9.0F}, 0.0F, RespawnAfter(0.6));
    const auto content = Leaving("varied", 60.0, points);
    using Left = std::map<std::uint32_t, std::vector<std::vector<Lying>>>;
    const auto played = [&](const std::uint64_t seed, const std::vector<std::uint32_t>& order, const int wait) {
        LootMatch match(content, seed);
        Left left;
        for (const std::uint32_t point : order) {
            match.Run(wait);
            const std::uint64_t turn = left[point].size();
            left[point].push_back(In(match.World(), match.Fell(point)));
            CHECK_MESSAGE(left[point].back() == Rolled(match.World(), "varied", KeyOf(match.World(), point, turn)), "[ml-key] the point's " << turn);
        }
        return left;
    };
    const Left once = played(7, {701, 702, 701, 702, 701, 702, 701, 702}, 0);
    CHECK_MESSAGE(played(7, {702, 702, 702, 701, 701, 702, 701, 701}, 11) == once, "[ml-deterministic]");
    CHECK_MESSAGE(played(8, {701, 702, 701, 702, 701, 702, 701, 702}, 0) != once, "[ml-seed]");
    const std::vector<std::vector<Lying>>& turns = once.at(701);
    CHECK_MESSAGE(std::set<std::vector<Lying>>(turns.begin(), turns.end()).size() == turns.size(), "[ml-turn] each of a point its own roll");
    CHECK_MESSAGE(turns != once.at(702), "[ml-key] another point");
    LootMatch match(content);
    PW::LootKey chest = KeyOf(match.World(), 701, 0);
    chest.source = PW::LootSource::Chest;
    CHECK_MESSAGE(Rolled(match.World(), "varied", chest) != turns.front(), "[ml-source] a chest of the same number");
}

TEST_CASE("world: monster loot: twenty killed at one point while a player takes, splits, puts in and drops: no item is nowhere, no round is made or lost") {
    LootMatch match(Leaving("varied", 3.0, Point(701, "beast", kStand, kHalfTurn, RespawnAfter(0.6))));
    K::World& world = match.World();
    const K::EntityId player = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 40), Entry("pack_basic", "backpack", 0, 0)}, kBeside);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    match.Run(3);
    using Counts = std::map<std::uint32_t, std::uint64_t>;  // by definition
    // What there is of each kind, under a holder with what is inside its items (0: anywhere).
    const auto counts = [&](const K::EntityId holder) {
        Counts found;
        for (const K::EntityId id : world.Keys<PW::Stack>()) {
            K::EntityId top = id;
            while (const PW::ItemIn* in = world.Get<PW::ItemIn>(top)) top = in->holder;
            if (holder == 0 || top == holder) found[world.Get<PW::Item>(id)->definition] += world.Get<PW::Stack>(id)->count;
        }
        return found;
    };
    const auto add = [](Counts& to, const Counts& more, const bool taken = false) {
        for (const auto& [definition, count] : more) taken ? to[definition] -= count : to[definition] += count;
        std::erase_if(to, [](const auto& entry) { return entry.second == 0; });
    };
    Counts all = counts(0);
    std::uint64_t gone = 0;
    const auto step = [&](const int steps) {
        for (int i = 0; i < steps; ++i) {
            // What lies in a corpse as the step begins is what goes with it: the removal is before the step's moves.
            std::map<K::EntityId, Counts> lying;
            for (const K::EntityId corpse : match.Corpses()) lying[corpse] = counts(corpse);
            match.Run(1);
            for (const auto& [corpse, held] : lying) {
                if (world.Alive(corpse)) continue;
                add(all, held, true);
                ++gone;
            }
            for (const K::EntityId corpse : match.Corpses()) {
                if (lying.contains(corpse)) continue;
                const std::uint64_t turn = world.Get<PW::MonsterSlot>(PW::SceneEntity(701))->turns - 1;
                for (const Lying& item : Rolled(world, "varied", KeyOf(world, 701, turn))) add(all, {{std::get<1>(item), std::get<3>(item)}});
            }
            for (const K::EntityId id : world.Keys<PW::Item>()) {
                const PW::ItemIn* in = world.Get<PW::ItemIn>(id);
                const bool lies = world.Get<PW::OnGround>(id) != nullptr;
                if ((in != nullptr) == lies || (in != nullptr && !world.Alive(in->holder))) FAIL_CHECK("[ml-conserved] an item nowhere, or in two places");
            }
            if (counts(0) != all) FAIL_CHECK("[ml-conserved] the rounds at " << TickOf(world));
        }
    };
    std::map<PW::ItemOpKind, int> done;
    std::uint64_t request = 1'000;
    const auto ask = [&](const PW::ItemOp& op) {
        const std::size_t before = world.Resource<ItemDriver>()->results.size();
        world.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{world.Get<PW::Owner>(player)->userId, 0, ++request, op});
        step(3);
        const auto& results = world.Resource<ItemDriver>()->results;
        REQUIRE(results.size() == before + 1);
        if (!results.back().refused) ++done[op.kind];
        return !results.back().refused;
    };
    int putIn = 0;
    for (int killed = 0; killed < 20; ++killed) {
        CAPTURE(killed);
        K::EntityId monster = 0;
        while ((monster = OutOf(world)) == 0 || !world.Get<PW::MonsterHealth>(monster)->Alive()) step(1);
        Slay(world, monster);
        step(2);
        const std::vector<K::EntityId> corpses = match.Corpses();
        const auto its = std::find_if(corpses.begin(), corpses.end(), [&](const K::EntityId id) { return world.Get<PW::Corpse>(id)->of == monster; });
        REQUIRE(its != corpses.end());
        // As a search of it whole leaves the player.
        *world.GetMut<PW::Searching>(player) = PW::Searching{.holder = *its};
        for (const Lying& item : In(world, *its)) world.GetMut<PW::Revealed>(player)->Add(*its, SlotOf(world, *its, std::get<0>(item)));
        step(2);
        const K::EntityId first = SlotOf(world, *its, 1);
        const K::EntityId mine = match.InSlot(player, kPocket1);
        switch (killed % 4) {
        case 0:
            if (first != 0) ask(Split(first, player, kPocket1 + 1, 1));
            break;
        case 1:
            if (mine != 0 && ask(Move(mine, *its, kSlots))) ++putIn;
            break;
        case 2:
            if (first != 0) ask(Stow(first, pack));
            break;
        default:
            if (first != 0) ask(Drop(first));
            break;
        }
    }
    step(static_cast<int>(Ticks(4.0)));
    for (const PW::ItemOpKind kind : {PW::ItemOpKind::Split, PW::ItemOpKind::Move, PW::ItemOpKind::Stow, PW::ItemOpKind::Drop}) {
        CHECK_MESSAGE(done[kind] > 0, "each kind of move was carried out: " << static_cast<int>(kind));
    }
    CHECK_MESSAGE(putIn > 0, "some of the player's own went with a corpse");
    CHECK_MESSAGE(gone >= 18U, "the corpses go: " << gone);
}

TEST_CASE("world: monster loot: a corpse goes at its time with all that is in it, and none before; without seconds it stays") {
    LootMatch match(Leaving("known", 2.0));
    K::World& world = match.World();
    REQUIRE(world.Keys<PW::Item>().empty());
    const K::EntityId corpse = match.Fell();
    match.Put(match.nails, SlotOf(world, corpse, 2), 1, 10);
    REQUIRE(world.Keys<PW::Item>().size() == 4U);
    const std::uint64_t gone = match.GoneTick(corpse);
    CHECK_MESSAGE(gone == world.Get<PW::Corpse>(corpse)->tick + Ticks(2.0), "[ml-goes] so long after it was left");
    match.RunTo(gone - 1);
    CHECK_MESSAGE((world.Alive(corpse) && world.Keys<PW::Item>().size() == 4U), "[ml-goes] not before");
    match.Run(1);
    CHECK_MESSAGE(!world.Alive(corpse), "[ml-goes] in the step");
    CHECK_MESSAGE(world.Keys<PW::Item>().empty(), "[ml-goes] the pack's nails too");
    LootMatch stays(Leaving("known", std::nullopt));
    const K::EntityId kept = stays.Fell();
    CHECK_MESSAGE(stays.GoneTick(kept) == PW::MonsterRemains::kNever, "[ml-stays]");
    stays.Run(static_cast<int>(Ticks(5.0)));
    CHECK_MESSAGE((stays.World().Alive(kept) && In(stays.World(), kept).size() == 3U), "[ml-stays]");
}

TEST_CASE("world: monster loot: no corpse goes while somebody searches it, done or not; it goes once they walk away") {
    LootMatch match(Leaving("known", 2.0));
    K::World& world = match.World();
    const K::EntityId player = match.Carrying({}, kBeside);
    const K::EntityId corpse = match.Fell();
    const std::uint64_t gone = match.GoneTick(corpse);
    match.Run(2);
    match.RunTo(gone - Ticks(0.75));
    match.UseCorpse(player, corpse);
    REQUIRE(match.SearchOf(player).holder == corpse);
    match.RunTo(gone + 2);
    CHECK_MESSAGE(match.SearchOf(player).next != 0U, "still searching");
    CHECK_MESSAGE(world.Alive(corpse), "[ml-searched]");
    match.RunTo(gone + Ticks(3.0));
    REQUIRE(match.RevealedTo(player).Done(corpse));
    CHECK_MESSAGE(world.Alive(corpse), "[ml-searched] done, and still beside it");
    match.Stand(player, {5.0F, 0.0F, 3.0F});
    match.Run(3);
    CHECK_MESSAGE(!world.Alive(corpse), "[ml-searched] left alone");
}

TEST_CASE("world: monster loot: a corpse searched and emptied goes once nobody is at it, and the one under it is found; one nobody searched waits") {
    LootMatch match(Leaving("known", 60.0, Point(701, "beast", kStand, kHalfTurn, RespawnAfter(0.6))));
    K::World& world = match.World();
    const K::EntityId player = match.Carrying({}, kBeside);
    const K::EntityId first = match.Fell();
    const K::EntityId second = match.Fell();
    match.Run(2);
    match.SearchWhole(player, first);
    REQUIRE(!match.Ask(player, Move(SlotOf(world, first, 1), player, kPocket1)).refused);
    REQUIRE(!match.Ask(player, Move(SlotOf(world, first, 2), player, kBackpack)).refused);
    match.Stand(player, {5.0F, 0.0F, 3.0F});
    match.Run(3);
    CHECK_MESSAGE(world.Alive(first), "[ml-emptied] a gun is left in it");
    match.Stand(player, kBeside);
    match.Run(2);
    match.SearchWhole(player, first);
    REQUIRE(!match.Ask(player, Move(SlotOf(world, first, 3), player, kPrimary)).refused);
    match.Run(5);
    CHECK_MESSAGE(world.Alive(first), "[ml-emptied] the player is beside it");
    match.Stand(player, {5.0F, 0.0F, 3.0F});
    match.Run(3);
    CHECK_MESSAGE(!world.Alive(first), "[ml-emptied]");
    REQUIRE_MESSAGE(world.Alive(second), "[ml-emptied] another's is not");
    match.Stand(player, kBeside);
    match.Run(2);
    match.UseCorpse(player, second);
    CHECK_MESSAGE(match.SearchOf(player).holder == second, "[ml-emptied] the next is reached");
    LootMatch bare(Leaving("bare", 60.0));
    const K::EntityId unknown = bare.Fell();
    bare.Run(static_cast<int>(Ticks(2.0)));
    CHECK_MESSAGE(bare.World().Alive(unknown), "[ml-emptied-unknown] that it is empty nobody knows");
}

namespace {
// A point whose monster is killed as soon as it comes, for so long: never more corpses than the declaration's bound.
void KillAll(const double playSeconds, const double lootSeconds) {
    constexpr double kRespawn = 5.0;
    PW::GameContent content = Beasts();
    const double remains = *content.characters.kinds.back().remainsSeconds;
    LootMatch match(Leaving("varied", lootSeconds, Point(701, "beast", kStand, kHalfTurn, RespawnAfter(kRespawn))));
    const std::size_t bound = static_cast<std::size_t>(std::ceil(lootSeconds / std::max(kRespawn, remains))) + 1;
    std::size_t most = 0;
    std::uint64_t killed = 0;
    for (std::uint64_t step = 0; step < Ticks(playSeconds); ++step) {
        const K::EntityId monster = OutOf(match.World());
        if (monster != 0 && match.World().Get<PW::MonsterHealth>(monster)->Alive()) {
            Slay(match.World(), monster);
            ++killed;
        }
        match.Run(1);
        most = std::max(most, match.Corpses().size());
    }
    MESSAGE("killed " << killed << ", at most " << most << " corpses at once, the bound " << bound);
    CHECK_MESSAGE(static_cast<double>(killed) >= playSeconds / kRespawn - 1.0, "one after another");
    CHECK_MESSAGE(most <= bound, "[ml-bound]");
    CHECK_MESSAGE(most + 1 >= bound, "[ml-bound] as many as there can be");
}
} // namespace

TEST_CASE("world: monster loot: killed one after another for a minute, a point has no more corpses at once than its times allow") { KillAll(60.0, 6.0); }
// The training ground's ten minutes, run by hand (--no-skip): the same at ten times the length.
TEST_CASE("world: monster loot: killed one after another for ten minutes" * doctest::skip()) { KillAll(600.0, 60.0); }

TEST_CASE("world: monster loot: on the ground it lies under the monster and around it, inside the arena, and goes at its time; what was taken stays, dropped again too") {
    // By the arena's side, facing along it across: one of the two around it would lie outside, and lies at its feet.
    constexpr Math::Vec3 kEdge{0.3F, 0.0F, 9.0F};
    LootMatch match(Leaving("known", 2.0, Point(701, "beast", kEdge, 0.5F * kHalfTurn) + ", " + Point(702, "beast", kStand, 0.0F), PW::LootPlace::Ground));
    K::World& world = match.World();
    const float around = world.Resource<PW::GameRules>()->tables.groundItems.dropDistance;
    const auto lie = [&](const std::uint32_t point) {
        const std::vector<K::EntityId> before = world.Keys<PW::OnGround>();
        Slay(world, OutOf(world, point));
        match.Run(1);
        std::vector<K::EntityId> lying;
        for (const K::EntityId id : world.Keys<PW::OnGround>()) {
            if (std::find(before.begin(), before.end(), id) == before.end()) lying.push_back(id);
        }
        std::sort(lying.begin(), lying.end());
        REQUIRE(lying.size() == 3U);
        return lying;
    };
    const auto from = [&](const K::EntityId item, const Math::Vec3& feet) { return Math::Length(world.Get<PW::OnGround>(item)->position - feet); };
    const std::vector<K::EntityId> open = lie(702);
    CHECK_MESSAGE(match.Corpses().empty(), "[ml-ground] no corpse");
    CHECK_MESSAGE(from(open[0], kStand) < 1e-3F, "[ml-ground] the first under it");
    for (const std::size_t i : {1U, 2U}) CHECK_MESSAGE(from(open[i], kStand) == doctest::Approx(around).epsilon(1e-3), "[ml-ground] around it");
    CHECK_MESSAGE(from(open[1], world.Get<PW::OnGround>(open[2])->position) == doctest::Approx(2.0F * around).epsilon(1e-3), "[ml-ground] evenly");
    CHECK_MESSAGE(world.Get<PW::Stack>(open[0])->count == 25U, "[ml-ground] with its state");
    // Taken and dropped again, in two steps and in one: a player's from then on.
    const K::EntityId player = match.Carrying({}, kStand + Math::Vec3{0.9F, 0.0F, 0.3F});
    match.Run(2);
    match.Take(player, open[0]);
    REQUIRE(world.Get<PW::ItemIn>(open[0]) != nullptr);
    REQUIRE(!match.Ask(player, Drop(open[0])).refused);
    REQUIRE(!match.TakeAndDropInOneStep(player, open[1]).refused);
    REQUIRE((world.Get<PW::OnGround>(open[0]) != nullptr && world.Get<PW::OnGround>(open[1]) != nullptr));
    const std::uint64_t gone = match.GoneTick(open[2]);
    REQUIRE(TickOf(world) < gone - 1);
    match.RunTo(gone - 1);
    CHECK_MESSAGE(world.Alive(open[2]), "[ml-ground-goes] not before");
    match.Run(1);
    CHECK_MESSAGE(!world.Alive(open[2]), "[ml-ground-goes]");
    match.Run(10);
    CHECK_MESSAGE(world.Alive(open[0]), "[ml-ground-taken]");
    CHECK_MESSAGE(world.Alive(open[1]), "[ml-ground-taken] taken and dropped in one step");
    for (const K::EntityId id : lie(701)) {
        const Math::Vec3 at = world.Get<PW::OnGround>(id)->position;
        CHECK_MESSAGE((at.x >= 0.0F && at.x <= 20.0F && at.z >= 0.0F && at.z <= 20.0F), "[ml-ground] inside: " << At(at));
    }
    // A pack is a thing of its own, empty or not: looked into and left alone it stays until its time.
    LootMatch looked(Leaving("known", 60.0, kOne, PW::LootPlace::Ground));
    Slay(looked.World(), OutOf(looked.World()));
    looked.Run(2);
    K::EntityId pack = 0;
    for (const K::EntityId id : looked.World().Keys<PW::OnGround>()) {
        if (looked.World().Get<PW::Item>(id)->definition == looked.pack) pack = id;
    }
    REQUIRE(pack != 0U);
    const K::EntityId looker = looked.Carrying({}, looked.World().Get<PW::OnGround>(pack)->position + Math::Vec3{0.0F, 0.0F, -0.9F});
    looked.Run(2);
    looked.Use(looker, pack);
    looked.Run(10);
    REQUIRE((looked.SearchOf(looker).holder == pack && looked.RevealedTo(looker).Done(pack)));
    looked.Stand(looker, {5.0F, 0.0F, 3.0F});
    looked.Run(5);
    REQUIRE(looked.SearchOf(looker).holder == 0U);
    CHECK_MESSAGE(looked.World().Alive(pack), "[ml-ground-emptied]");
    LootMatch stays(Leaving("known", std::nullopt, kOne, PW::LootPlace::Ground));
    Slay(stays.World(), OutOf(stays.World()));
    stays.Run(static_cast<int>(Ticks(4.0)));
    CHECK_MESSAGE(stays.World().Keys<PW::OnGround>().size() == 3U, "[ml-ground-stays]");
}

TEST_CASE("world: monster loot: Clients have the corpse and nothing of what is in it until they search it; one that comes back or comes late has the same corpse; it goes for all") {
    const auto content = Leaving("known", 12.0);
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, {}}, {2, {}}, {3, {}}};
    Session session(3, 4, 0, content, {}, 60, std::nullopt, content, Survival(), {}, carried, &WithItemDriver);
    std::unique_ptr<O::Product> late = std::move(session.clients[2]);
    session.Frames(60);
    K::World& match = session.Match();
    const K::EntityId one = PlayerOf(match, 1);
    REQUIRE((one != 0 && PlayerOf(match, 2) != 0));
    match.GetMut<PW::PlayerBody>(one)->feet = kBeside;
    const K::EntityId monster = OutOf(match);
    Slay(match, monster);
    session.Frames(20);
    REQUIRE(match.Keys<PW::Corpse>().size() == 1U);
    const K::EntityId corpse = match.Keys<PW::Corpse>().front();
    const auto seen = [&](const std::size_t client, const std::string& when) {
        CAPTURE(client);
        CAPTURE(when);
        K::World& world = session.Client(client);
        REQUIRE_MESSAGE(world.Get<PW::Corpse>(corpse) != nullptr, "[ml-clients]");
        CHECK_MESSAGE(*world.Get<PW::Corpse>(corpse) == *match.Get<PW::Corpse>(corpse), "[ml-clients] all of it, whose too");
        CHECK_MESSAGE(PW::SlotsOf(*world.Resource<PW::GameRules>(), *world.Get<PW::Container>(corpse)).size() == kSlots, "[ml-clients] its slots");
        CHECK_MESSAGE(world.Get<PW::MonsterRemains>(corpse) == nullptr, "[ml-clients] not when it goes");
    };
    for (const std::size_t client : {0U, 1U}) {
        seen(client, "left");
        CHECK_MESSAGE(session.Client(client).Keys<PW::Item>().empty(), "[ml-hidden]");
    }
    // The first searches it whole and takes the nails.
    const K::EntityId nails = SlotOf(match, corpse, 1), gun = SlotOf(match, corpse, 3);
    *match.GetMut<PW::Searching>(one) = PW::Searching{.holder = corpse};
    session.Frames(static_cast<int>(Ticks(2.0)));
    REQUIRE(match.Get<PW::Revealed>(one)->Done(corpse));
    CHECK_MESSAGE(In(session.Client(0), corpse).size() == 3U, "[ml-hidden] the searcher has them");
    CHECK_MESSAGE(session.Client(1).Keys<PW::Item>().empty(), "[ml-hidden] nobody else");
    match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 1, Move(nails, one, kPocket1)});
    session.Frames(10);
    REQUIRE(match.Get<PW::ItemIn>(nails)->holder == one);
    CHECK_MESSAGE(session.Client(1).Get<PW::Item>(nails) != nullptr, "[ml-hidden] what a player carries is seen");
    const std::size_t items = match.Keys<PW::Item>().size();
    // One goes and comes back; another comes for the first time.
    session.Close(1);
    session.Frames(10);
    session.clients[1] = BuildClient(content, std::make_shared<N::MemoryLink>(session.links[1].second), 2, [c = session.clock] { return *c; }, 0, Survival());
    session.clients[2] = std::move(late);
    session.Frames(90);
    REQUIRE(PlayerOf(match, 3) != 0);
    for (const std::size_t client : {0U, 1U, 2U}) seen(client, "come again, and come late");
    CHECK_MESSAGE((match.Keys<PW::Corpse>().size() == 1U && match.Keys<PW::Item>().size() == items), "[ml-again] nothing is rolled again");
    CHECK_MESSAGE((In(match, corpse).size() == 2U && SlotOf(match, corpse, 3) == gun), "[ml-again] what was left in it");
    CHECK_MESSAGE(session.Client(2).Get<PW::Item>(nails) != nullptr, "[ml-again] the nails, where they are now");
    match.GetMut<PW::PlayerBody>(one)->feet = {5.0F, 0.0F, 3.0F};
    session.Frames(static_cast<int>(Ticks(13.0)));
    CHECK_MESSAGE(!match.Alive(corpse), "[ml-goes-for-all]");
    for (const std::size_t client : {0U, 1U, 2U}) {
        CAPTURE(client);
        CHECK_MESSAGE(session.Client(client).Keys<PW::Corpse>().empty(), "[ml-goes-for-all]");
        CHECK_MESSAGE(session.Client(client).Get<PW::Item>(gun) == nullptr, "[ml-goes-for-all] nor what was in it");
    }
}

TEST_CASE("world: monster loot: a Local World leaves and clears a corpse as a Match does") {
    const auto content = Leaving("known", 2.0);
    O::ProductDescription description;
    description.name = "pvp-solo";
    ReadShippedMaps(description);
    description.worlds.push_back(Stepped(PW::LocalWorld({.content = content, .arena = 0, .localUser = 9, .carried = {{9, {}}}})));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    K::World& world = GameWorld(*product);
    const auto run = [&](const std::uint64_t steps) {
        for (std::uint64_t i = 0; i < steps; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    };
    run(3);
    Slay(world, OutOf(world));
    run(2);
    REQUIRE_MESSAGE(world.Keys<PW::Corpse>().size() == 1U, "[ml-local]");
    const K::EntityId corpse = world.Keys<PW::Corpse>().front();
    CHECK_MESSAGE(In(world, corpse) == Rolled(world, "known", KeyOf(world, 701, 0)), "[ml-local]");
    run(Ticks(1.5));
    CHECK_MESSAGE(world.Alive(corpse), "[ml-local] not yet");
    run(Ticks(1.0));
    CHECK_MESSAGE((!world.Alive(corpse) && world.Keys<PW::Item>().empty()), "[ml-local] gone with all of it");
}

TEST_CASE("world: monster loot: the shipped training ground's monster is killed, searched and a thing taken: of the table its spawn names") {
    // What the shipped spawn leaves, where and for how long is its author's to change: here only the scene is as shipped.
    for (const std::string table : {"monster_small", "crate_weapon"}) {
        CAPTURE(table);
        const auto content = std::make_shared<PW::GameContent>(*ContentAsShipped());
        const auto index = PW::FindLootTable(content->loot, table);
        const auto spawn = std::find_if(content->monsterSpawns.begin(), content->monsterSpawns.end(), [](const PW::MonsterSpawn& one) { return one.id == "hooded_spirit"; });
        REQUIRE((index.has_value() && spawn != content->monsterSpawns.end()));
        spawn->loot = PW::MonsterLoot{.table = *index, .seconds = 60.0};
        LootMatch match(content);
        K::World& world = match.World();
        match.Run(2);
        const K::EntityId monster = OutOf(world);
        REQUIRE(monster != 0);
        // A seed the first of the point leaves something with.
        const PW::LootKey key = KeyOf(world, 701, 0);
        std::uint64_t seed = 1;
        const auto nothing = [&] { return Rolled(world, table, {seed, key.source, key.id, key.rolled}).empty(); };
        while (seed < 1'000 && nothing()) ++seed;
        REQUIRE(!nothing());
        world.ResourceMut<PW::LootSeed>()->value = seed;
        const Math::Vec3 stood = world.Get<PW::MonsterBody>(monster)->feet;
        const float yaw = world.Get<PW::MonsterBody>(monster)->yaw;
        const K::EntityId corpse = match.Fell();
        match.Run(2);
        CHECK_MESSAGE(In(world, corpse) == Rolled(world, table, KeyOf(world, 701, 0)), "[ml-shipped] its table's");
        CHECK_MESSAGE(PW::SlotsOf(*world.Resource<PW::GameRules>(), *world.Get<PW::Container>(corpse)).size() == 6U, "[ml-shipped] its slots");
        const K::EntityId player = match.Carrying({}, stood + Math::Vec3{std::sin(yaw), 0.0F, std::cos(yaw)});
        match.Run(2);
        match.SearchWhole(player, corpse);
        const K::EntityId first = SlotOf(world, corpse, 1);
        REQUIRE(first != 0);
        const bool gun = world.Get<PW::WeaponTiming>(first) != nullptr;
        CHECK_MESSAGE(!match.Ask(player, Move(first, player, gun ? kPrimary : kPocket1)).refused, "[ml-shipped] taken");
        CHECK_MESSAGE(world.Get<PW::ItemIn>(first)->holder == player, "[ml-shipped] taken");
    }
}
