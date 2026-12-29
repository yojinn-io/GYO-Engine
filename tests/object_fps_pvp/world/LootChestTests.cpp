// The loot chests (world/LootChests.hpp, Fixtures.hpp's LootChest; loot-tables declaration, judgments L9, L10 and L12 to
// L15), from outside: what a chest holds after the first step, who is told of it, how it is searched, and what goes in
// and out of its slots. The searches of the ground and of corpses are SearchTests'.
#include <doctest/doctest.h>

#include "ChestTestSupport.hpp"
#include "SearchTestSupport.hpp"

#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/LootChests.hpp"

#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <map>
#include <random>
#include <set>
#include <tuple>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

// An item as (its slot, its definition, rounds, count).
using Lying = std::tuple<std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t>;

// What lies in a holder's slots, by slot.
std::vector<Lying> In(K::World& world, const K::EntityId holder) {
    std::vector<Lying> lying;
    for (const K::EntityId id : world.Keys<PW::ItemIn>()) {
        const PW::ItemIn& in = *world.Get<PW::ItemIn>(id);
        if (in.holder != holder) continue;
        const PW::Magazine* magazine = world.Get<PW::Magazine>(id);
        const PW::Stack* stack = world.Get<PW::Stack>(id);
        lying.emplace_back(in.slot, world.Get<PW::Item>(id)->definition, magazine != nullptr ? magazine->rounds : 0, stack != nullptr ? stack->count : 0);
    }
    std::sort(lying.begin(), lying.end());
    return lying;
}

// What the chest's table gives with the World's seed: each item in the next slot from the first.
std::vector<Lying> Rolled(K::World& world, const K::EntityId chest) {
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    std::vector<Lying> lying;
    const PW::LootKey key{world.Resource<PW::LootSeed>()->value, PW::LootSource::Chest, chest, 0};
    for (const PW::ItemInstance& made : PW::RollLoot(rules.loot, PW::TablesOf(rules), world.Get<PW::LootChest>(chest)->table, key)) {
        lying.emplace_back(static_cast<std::uint32_t>(lying.size()) + 1, made.item.definition, made.magazine ? made.magazine->rounds : 0,
                           made.stack ? made.stack->count : 0);
    }
    return lying;
}

K::EntityId SlotOf(K::World& world, const K::EntityId holder, const std::uint32_t slot) {
    for (const K::EntityId id : world.Keys<PW::ItemIn>()) {
        const PW::ItemIn& in = *world.Get<PW::ItemIn>(id);
        if (in.holder == holder && in.slot == slot) return id;
    }
    return 0;
}

// The input that looks from a player's eye at the middle of the chest.
PW::PlayerInput LookAtChest(K::World& world, const K::EntityId player, const K::EntityId chest = kChest) {
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    const auto* pose = world.Get<GYO::Engine::Transform::Transform>(chest);
    REQUIRE(pose != nullptr);
    return LookFrom(world.Get<PW::PlayerBody>(player)->feet + Math::Vec3{0.0F, sim::EyeHeight(rules.characters.Player().bodySize, false), 0.0F}, pose->translation);
}
void UseChest(SearchMatch& match, const K::EntityId player) { match.UseLooking(player, LookAtChest(match.World(), player)); }
// Searches the chest until nothing in it waits to be revealed.
void SearchAll(SearchMatch& match, const K::EntityId player) {
    UseChest(match, player);
    REQUIRE(match.SearchOf(player).holder == kChest);
    for (int i = 0; i < 40 && match.SearchOf(player).next != 0; ++i) match.UntilRevealed(player);
    REQUIRE(match.SearchOf(player).next == 0U);
}

} // namespace

TEST_CASE("world: loot chest: the first step fills each chest with what its table rolls for it, one item a slot from the first; nothing fills it again") {
    const auto content = ChestContent(ChestObject(501, kBefore, "crate_common", 12) + "," + ChestObject(502, {7.5F, 0.0F, 5.0F}, "crate_common", 12) + "," +
                                      ChestObject(503, {10.5F, 0.0F, 5.0F}, "crate_weapon", 8) + "," + ChestObject(504, {13.5F, 0.0F, 5.0F}, "known_crate", 4));
    std::set<std::vector<Lying>> different;
    for (const std::uint64_t seed : {3ULL, 4ULL, 5ULL, 6ULL}) {
        CAPTURE(seed);
        auto links = N::MemoryLink::Pair({});
        auto match = BuildMatch(content, std::make_shared<N::MemoryLink>(links.first), std::make_shared<PW::Seats>(), [] { return N::NetTime{0}; }, 0, {}, 60,
                                Survival(), {}, {}, [seed](PW::WorldOptions& options) { options.lootSeed = seed; });
        K::World& world = GameWorld(*match);
        REQUIRE(static_cast<bool>(match->RunFrame()));
        std::map<K::EntityId, std::vector<Lying>> filled;
        for (const std::uint32_t id : {501U, 502U, 503U, 504U}) {
            const K::EntityId chest = PW::SceneEntity(id);
            CAPTURE(id);
            REQUIRE(world.Get<PW::LootChest>(chest) != nullptr);
            filled[chest] = In(world, chest);
            CHECK_MESSAGE(filled[chest] == Rolled(world, chest), "[pvp-chest-fill] the table's roll for this chest");
            different.insert(filled[chest]);
        }
        CHECK_MESSAGE(filled[PW::SceneEntity(503)].size() >= 2, "[pvp-chest-fill] a weapon crate always has a gun and its ammunition");
        const auto& known = filled[PW::SceneEntity(504)];
        REQUIRE(known.size() == 4U);
        CHECK_MESSAGE((std::get<2>(known[0]) == 7U && std::get<3>(known[1]) == 25U && std::get<3>(known[2]) == 35U), "[pvp-chest-fill] rounds and counts");

        // One emptied, the others as they were: nothing comes back.
        const K::EntityId emptied = PW::SceneEntity(504);
        for (std::uint32_t slot = 1; slot <= 4; ++slot) world.Despawn(SlotOf(world, emptied, slot));
        const std::size_t items = world.Keys<PW::Item>().size();
        for (int i = 0; i < 200; ++i) REQUIRE(static_cast<bool>(match->RunFrame()));
        CHECK_MESSAGE(In(world, emptied).empty(), "[pvp-chest-fill-once] a chest emptied stays empty");
        CHECK_MESSAGE(In(world, PW::SceneEntity(501)) == filled[PW::SceneEntity(501)], "[pvp-chest-fill-once]");
        CHECK_MESSAGE(world.Keys<PW::Item>().size() == items, "[pvp-chest-fill-once] no item anywhere");
    }
    CHECK_MESSAGE(different.size() > 8, "[pvp-chest-fill] another chest, another match: another roll (" << different.size() << " of at most 13)");
}

TEST_CASE("world: loot chest: a Match and two Clients: before the start no Client has anything of a chest") {
    const auto content = KnownChest(kBefore);
    Session session(2, 4, 0, content, {1, 2}, 60, std::nullopt, content, Survival(), {}, {{1, {}}, {2, {}}});
    session.Frames(90);
    REQUIRE(session.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Waiting);
    REQUIRE(In(session.Match(), kChest).size() == 4U);
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        CHECK_MESSAGE(session.Client(i).Get<PW::LootChest>(kChest) != nullptr, "the chest itself is the scene's: every Client has it");
        CHECK_MESSAGE(session.Client(i).Keys<PW::Item>().empty(), "[pvp-chest-hidden] nothing of what lies in it");
    }
}

TEST_CASE("world: loot chest: a Match and two Clients: what is revealed, and what the searcher puts in, reach only the searcher's Client; one that joins later has nothing") {
    const auto content = KnownChest(kBefore);
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, {Entry("nail_ammo", "pocket_1", 0, 40)}}, {2, {}}, {3, {}}};
    Session session(3, 4, 0, content, {}, 60, std::nullopt, content, Survival(), {}, carried, &WithItemDriver);
    // The third Client starts later (its frames do not run before).
    std::unique_ptr<O::Product> later = std::move(session.clients[2]);
    session.Frames(60);
    K::World& match = session.Match();
    const K::EntityId a = PlayerOf(match, 1);
    const K::EntityId b = PlayerOf(match, 2);
    REQUIRE((a != 0 && b != 0));
    match.GetMut<PW::PlayerBody>(a)->feet = kFeet;
    match.GetMut<PW::PlayerBody>(b)->feet = {5.3F, 0.0F, 4.0F};
    const K::EntityId first = SlotOf(match, kChest, 1);
    const K::EntityId second = SlotOf(match, kChest, 2);
    const K::EntityId mine = SlotOf(match, a, kPocket1);
    REQUIRE((first != 0 && second != 0 && mine != 0));
    session.Frames(20);
    K::World& seesA = session.Client(0);
    K::World& seesB = session.Client(1);
    // What a Client has of the chest's four items.
    const std::vector<Lying> lying = In(match, kChest);
    REQUIRE(lying.size() == 4U);
    CHECK_MESSAGE((In(seesA, kChest).empty() && In(seesB, kChest).empty()), "[pvp-chest-hidden] not searched: no one has its items");
    for (std::uint32_t slot = 1; slot <= 4; ++slot) {
        const K::EntityId item = SlotOf(match, kChest, slot);
        CHECK_MESSAGE((seesA.Get<PW::Item>(item) == nullptr && seesB.Get<PW::Item>(item) == nullptr), "[pvp-chest-hidden] nor the item without its place");
    }

    // A searches it until the first item is revealed to it.
    const PW::PlayerInput look = LookAtChest(match, a);
    session.Frames(10, {look});
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    session.Frames(1, {press});
    for (int i = 0; i < 200 && !match.Get<PW::Revealed>(a)->Has(kChest, first); ++i) session.Frames(1, {look});
    REQUIRE_MESSAGE(match.Get<PW::Revealed>(a)->Has(kChest, first), "a's search revealed the first item");
    session.Frames(10, {look});
    REQUIRE(!match.Get<PW::Revealed>(a)->Has(kChest, second));
    CHECK_MESSAGE((seesA.Get<PW::ItemIn>(first) != nullptr && seesA.Get<PW::ItemIn>(first)->holder == kChest),
                  "[pvp-chest-shown] the searcher's Client has the revealed item in the chest");
    CHECK_MESSAGE(In(seesA, kChest).size() == 1U, "[pvp-chest-hidden] and only it");
    CHECK_MESSAGE(seesB.Get<PW::Item>(first) == nullptr, "[pvp-chest-reveal-shared] another's Client has nothing of it");

    // A puts its nails in: B, which had them in A's pocket, has them no longer.
    REQUIRE(seesB.Get<PW::Item>(mine) != nullptr);
    match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 1, Move(mine, kChest, 9)});
    session.Frames(10, {look});
    REQUIRE(match.Get<PW::ItemIn>(mine)->holder == kChest);
    CHECK_MESSAGE((seesA.Get<PW::ItemIn>(mine) != nullptr && seesA.Get<PW::ItemIn>(mine)->holder == kChest), "[pvp-chest-shown] what the searcher put in");
    CHECK_MESSAGE(seesB.Get<PW::Item>(mine) == nullptr, "[pvp-chest-reveal-shared] another's Client has nothing of what was put in");

    // One that joins now, with items revealed and put in: nothing either.
    session.clients[2] = std::move(later);
    session.Frames(90, {look});
    REQUIRE_MESSAGE(PlayerOf(match, 3) != 0, "the third is in the match");
    K::World& seesC = session.Client(2);
    REQUIRE(PlayerOf(seesC, 3) != 0);
    CHECK_MESSAGE(seesC.Get<PW::LootChest>(kChest) != nullptr, "it has the chest");
    CHECK_MESSAGE(In(seesC, kChest).empty(), "[pvp-chest-hidden] joining later: nothing of what lies in it");
    CHECK_MESSAGE((seesC.Get<PW::Item>(first) == nullptr && seesC.Get<PW::Item>(mine) == nullptr), "[pvp-chest-reveal-shared] joining later");

    // Taken out into A's pocket it is a player's item: every Client has it, held by A.
    match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 2, Move(first, a, kPrimary)});
    session.Frames(10, {look});
    REQUIRE(match.Get<PW::ItemIn>(first)->holder == a);
    for (std::size_t i = 0; i < 3; ++i) {
        CAPTURE(i);
        const PW::ItemIn* in = session.Client(i).Get<PW::ItemIn>(first);
        CHECK_MESSAGE((in != nullptr && in->holder == a), "[pvp-chest-shown] taken: held by A at every Client");
    }
}

TEST_CASE("world: loot chest: E starts a search that reveals its items one by one in slot order; E again does nothing; it stops a body") {
    SearchMatch match(KnownChest(kBefore));
    const K::EntityId player = match.Carrying({}, kFeet);
    match.Run(3);
    std::vector<K::EntityId> slots;
    for (std::uint32_t slot = 1; slot <= 4; ++slot) slots.push_back(SlotOf(match.World(), kChest, slot));
    UseChest(match, player);
    REQUIRE_MESSAGE(match.SearchOf(player).holder == kChest, "[pvp-chest-searchable] E at a chest searches it");
    CHECK_MESSAGE(match.RevealedTo(player).items.empty(), "[pvp-chest-searchable] nothing is revealed at once");
    std::vector<K::EntityId> order;
    std::vector<std::uint64_t> at;
    for (int step = 0; step < 600 && order.size() < 4; ++step) {
        match.Run(1);
        const std::vector<K::EntityId> now = ItemsOf(match.RevealedTo(player));
        if (now.size() == order.size()) continue;
        REQUIRE(now.size() == order.size() + 1);
        for (const K::EntityId item : now) {
            if (std::find(order.begin(), order.end(), item) == order.end()) order.push_back(item);
        }
        at.push_back(TickOf(match.World()));
        if (order.size() == 2) {
            // E again while the third is timed: the search goes on as it was timed.
            const PW::Searching timed = match.SearchOf(player);
            UseChest(match, player);
            CHECK_MESSAGE((match.SearchOf(player).holder == timed.holder && match.SearchOf(player).next == timed.next), "[pvp-chest-e-again] its timing goes on");
        }
    }
    CHECK_MESSAGE(order == slots, "[pvp-chest-searchable] in the order of its slots");
    REQUIRE(at.size() == 4U);
    for (std::size_t i = 1; i < at.size(); ++i) CHECK_MESSAGE(at[i] - at[i - 1] == match.Each(), "[pvp-chest-searchable] each its seconds apart");

    UseChest(match, player);
    CHECK_MESSAGE(match.SearchOf(player).holder == kChest, "[pvp-chest-e-again] all revealed, E again: still searched");
    CHECK_MESSAGE(In(match.World(), kChest).size() == 4U, "[pvp-chest-e-again] nothing is picked up");
    CHECK_MESSAGE((match.World().Get<PW::Item>(kChest) == nullptr && match.World().Get<PW::ItemIn>(kChest) == nullptr), "[pvp-chest-e-again] the chest is no item");

    PW::PlayerInput forward;
    forward.present = 1;
    forward.forward = 1.0F;
    match.Steer(player, forward);
    match.Run(240);
    CHECK_MESSAGE(match.Body(player).feet.z < kBefore.z - 0.3F, "[pvp-chest-solid] the body stops at its front: " << match.Body(player).feet.z);
}

TEST_CASE("world: loot chest: a search stops when the searcher walks out of reach or dies, and begins anew the next time") {
    SearchMatch match(KnownChest(kBefore));
    const K::EntityId player = match.Carrying({}, kFeet);
    match.Run(3);
    const K::EntityId first = SlotOf(match.World(), kChest, 1);
    const K::EntityId second = SlotOf(match.World(), kChest, 2);
    UseChest(match, player);
    match.UntilRevealed(player);
    REQUIRE(match.RevealedTo(player).Has(kChest, first));
    match.World().GetMut<PW::PlayerBody>(player)->feet = {4.5F, 0.0F, 2.0F};
    match.Run(2);
    CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-chest-stops] out of reach");
    CHECK_MESSAGE(!match.RevealedTo(player).Has(kChest, first), "[pvp-stop-away] a chest too");
    CHECK_MESSAGE(match.Ask(player, Move(first, player, kPrimary)).refused.has_value(), "[pvp-chest-stops] nothing is taken from afar");
    match.World().GetMut<PW::PlayerBody>(player)->feet = kFeet;
    match.Run(2);
    UseChest(match, player);
    match.UntilRevealed(player);
    CHECK_MESSAGE((match.RevealedTo(player).Has(kChest, first) && !match.RevealedTo(player).Has(kChest, second)), "[pvp-stop-away] from the first");
    REQUIRE(match.SearchOf(player).holder == kChest);
    match.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Dead;
    match.World().GetMut<PW::PlayerCombat>(player)->respawnTick = ~std::uint64_t{0};
    match.Run(2);
    CHECK_MESSAGE((match.SearchOf(player).holder == 0U && !match.RevealedTo(player).Has(kChest, first)), "[pvp-chest-stops] dead");
}

TEST_CASE("world: loot chest: any item goes into any of its slots; a player's slots take their kinds alone, a swap's both ways; a pack goes in with what is in it, known to who put it there") {
    SearchMatch match(KnownChest(kBefore));
    const K::EntityId player = match.Carrying(PackAndNails(), kFeet);
    K::World& world = match.World();
    const K::EntityId gun = match.InSlot(player, kPrimary);
    const K::EntityId fifty = match.InSlot(player, kPocket1);
    const K::EntityId ownPack = match.InSlot(player, kBackpack);
    const K::EntityId packed = match.Put(match.nails, ownPack, 1, 10);
    match.Run(3);
    const K::EntityId chestNails = SlotOf(world, kChest, 2);
    const K::EntityId chestPack = SlotOf(world, kChest, 4);
    CHECK_MESSAGE(match.Ask(player, Move(chestNails, player, kPocket1 + 2)).refused.has_value(), "[pvp-chest-any] not searched: nothing is taken");
    SearchAll(match, player);
    const auto in = [&](const K::EntityId item) { return std::pair{world.Get<PW::ItemIn>(item)->holder, world.Get<PW::ItemIn>(item)->slot}; };

    CHECK_MESSAGE(!match.Ask(player, Move(fifty, kChest, 5)).refused, "[pvp-chest-any] nails");
    CHECK_MESSAGE(!match.Ask(player, Move(gun, kChest, 12)).refused, "[pvp-chest-any] a gun, in the last slot");
    CHECK_MESSAGE(!match.Ask(player, Move(ownPack, kChest, 7)).refused, "[pvp-chest-pack-full] a pack with nails in it");
    CHECK((in(ownPack) == std::pair{kChest, 7U} && in(packed) == std::pair{ownPack, 1U}));
    CHECK_MESSAGE((match.RevealedTo(player).Has(kChest, packed) && match.SearchOf(player).next == 0U), "[pvp-chest-pack-known] its own: nothing to search for");
    CHECK_MESSAGE(!match.Ask(player, Move(packed, player, kPocket1 + 2)).refused, "[pvp-chest-pack-full] the nails out of it");
    CHECK_MESSAGE(!match.Ask(player, Stow(packed, ownPack)).refused, "[pvp-chest-pack-full] and into it there");
    CHECK_MESSAGE(match.RevealedTo(player).Has(kChest, packed), "[pvp-chest-pack-known] stowed there too");
    // Another has it to find.
    const K::EntityId other = match.Carrying({}, kFeet + Math::Vec3{0.6F, 0.0F, 0.0F});
    match.Run(2);
    UseChest(match, other);
    while (match.SearchOf(other).next != 0) {
        CHECK_MESSAGE((match.SearchOf(other).left != 1 || !match.RevealedTo(other).Has(kChest, packed)), "[pvp-chest-pack-known] the last");
        match.UntilRevealed(other);
    }
    CHECK_MESSAGE(match.RevealedTo(other).Has(kChest, packed), "[pvp-search-shut-packs] in a chest too");
    REQUIRE(!match.Ask(player, Move(packed, player, kPocket1 + 2)).refused);
    CHECK((in(fifty) == std::pair{kChest, 5U} && in(gun) == std::pair{kChest, 12U} && in(ownPack) == std::pair{kChest, 7U}));
    CHECK_MESSAGE(match.Ask(player, Move(fifty, kChest, 13)).refused == PW::ItemRefusal::NoSuchSlot, "[pvp-chest-slots] twelve slots, no more");

    CHECK_MESSAGE(match.Ask(player, Move(chestNails, player, kPrimary)).refused == PW::ItemRefusal::WrongKind, "[pvp-chest-any-chest-only] nails are no weapon");
    CHECK_MESSAGE(match.Ask(player, Move(gun, player, kBackpack)).refused == PW::ItemRefusal::WrongKind, "[pvp-chest-any-chest-only] a gun on the back");
    CHECK_MESSAGE(match.Ask(player, Move(chestPack, player, kPrimary)).refused == PW::ItemRefusal::WrongKind, "[pvp-chest-any-chest-only] a pack in the hands");
    CHECK_MESSAGE(!match.Ask(player, Move(gun, player, kPrimary)).refused, "back in its own slot");
    CHECK_MESSAGE(!match.Ask(player, Move(ownPack, player, kBackpack)).refused, "back on the back");

    // A swap: the pack worn stays; one in a pocket changes places with the chest's, with what is in it, whichever is
    // dragged. Nails and a gun do not.
    const std::uint32_t pocket = kPocket1 + 3;
    CHECK_MESSAGE(match.Ask(player, Move(chestPack, player, kBackpack)).refused == PW::ItemRefusal::SlotTaken, "[pvp-chest-swap-worn] what is worn is put down first");
    REQUIRE(!match.Ask(player, Move(ownPack, player, pocket)).refused);
    CHECK_MESSAGE(!match.Ask(player, Move(chestPack, player, pocket)).refused, "[pvp-chest-swap] a pack for a pack");
    CHECK_MESSAGE((in(chestPack) == std::pair{player, pocket} && in(ownPack) == std::pair{kChest, 4U}), "[pvp-chest-swap] the two changed places");
    REQUIRE(!match.Ask(player, Move(chestPack, player, kBackpack)).refused);
    REQUIRE(!match.Ask(player, Move(packed, chestPack, 1)).refused);
    REQUIRE(!match.Ask(player, Move(chestPack, player, pocket)).refused);
    CHECK_MESSAGE(!match.Ask(player, Move(ownPack, player, pocket)).refused, "[pvp-chest-pack-full] the chest's dragged");
    CHECK_MESSAGE((in(chestPack) == std::pair{kChest, 4U} && in(ownPack) == std::pair{player, pocket} && in(packed) == std::pair{chestPack, 1U}), "[pvp-chest-pack-full] with what is in it");
    CHECK_MESSAGE(!match.Ask(player, Move(ownPack, kChest, 4)).refused, "[pvp-chest-pack-full] one's own dragged");
    CHECK((in(chestPack) == std::pair{player, pocket} && in(ownPack) == std::pair{kChest, 4U} && in(packed) == std::pair{chestPack, 1U}));
    CHECK_MESSAGE(match.Ask(player, Move(gun, kChest, 2)).refused == PW::ItemRefusal::SlotTaken, "[pvp-chest-any-chest-only] the nails do not go where the gun was");
    CHECK_MESSAGE(match.Ask(player, Move(chestNails, player, kPrimary)).refused == PW::ItemRefusal::WrongKind, "[pvp-chest-any-chest-only] nor the other way");
    CHECK((in(gun) == std::pair{player, kPrimary} && in(chestNails) == std::pair{kChest, 2U}));
}

// What a thing is does not matter, only what it has (container-on-object declaration 2.1): no chest, no corpse.
TEST_CASE("world: containers: an entity of neither kind that has a Container is searched, taken from and put into; one without is not") {
    SearchMatch match;
    K::World& world = match.World();
    const auto stand = [&](const Math::Vec3 at) {
        const K::EntityId id = match.nextItem++;
        const PW::FixtureShape shape{.at = at, .size = {1.0F, 0.6F, 0.6F}};
        world.Insert(id, PW::Interactable{});
        world.Insert(id, GYO::Engine::Physics3d::Collider{GYO::Engine::Physics3d::Shape{PW::FixtureBox(shape)}});
        world.Insert(id, PW::FixturePose(shape));
        return id;
    };
    const K::EntityId bare = stand(kBefore + Math::Vec3{3.0F, 0.0F, 0.0F});
    const K::EntityId holder = stand(kBefore);
    world.Insert(holder, PW::Container{PW::NumberedSlots{3}});
    const K::EntityId inside = match.Put(match.nails, holder, 2, 25);
    const K::EntityId player = match.Carrying(PackAndNails(), kFeet);
    match.Run(3);
    const K::EntityId own = match.InSlot(player, kPocket1);

    match.UseLooking(player, LookAtChest(world, player, holder));
    REQUIRE_MESSAGE(match.SearchOf(player).holder == holder, "[pvp-container-any] searched");
    match.UntilRevealed(player);
    CHECK_MESSAGE(match.RevealedTo(player).Has(holder, inside), "[pvp-container-any] revealed");
    CHECK_MESSAGE(!match.Ask(player, Move(inside, player, kPocket1 + 2)).refused, "[pvp-container-any] taken");
    CHECK_MESSAGE(!match.Ask(player, Move(own, holder, 3)).refused, "[pvp-container-any] put in its last slot");
    CHECK((world.Get<PW::ItemIn>(own)->holder == holder && world.Get<PW::ItemIn>(own)->slot == 3U));
    CHECK_MESSAGE(match.Ask(player, Move(inside, holder, 4)).refused == PW::ItemRefusal::NoSuchSlot, "[pvp-container-any] three slots, no more");

    world.GetMut<PW::PlayerBody>(player)->feet = kFeet + Math::Vec3{3.0F, 0.0F, 0.0F};
    match.Run(3);
    match.UseLooking(player, LookAtChest(world, player, bare));
    CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-container-any] nothing to search in it");
    // The same press at the same thing once it has slots: that alone was missing.
    world.Insert(bare, PW::Container{PW::NumberedSlots{1}});
    match.Run(1);
    match.UseLooking(player, LookAtChest(world, player, bare));
    CHECK_MESSAGE(match.SearchOf(player).holder == bare, "[pvp-container-any] with slots, searched");
}

// Conservation: two players at one chest ask at random, both in the same step, a thousand times. After each, every item
// is in one place, a holder's slot has one item, and of each definition there is as much as before.
TEST_CASE("world: loot chest: conservation over a thousand random moves, splits, merges, swaps and drops of two players at one chest") {
    SearchMatch match(KnownChest(kBefore));
    K::World& world = match.World();
    const K::EntityId players[2] = {match.Carrying(PackAndNails(), {4.2F, 0.0F, 4.0F}), match.Carrying(PackAndNails(), {4.9F, 0.0F, 4.0F})};
    match.Run(3);
    for (const K::EntityId player : players) SearchAll(match, player);

    // Of each definition: how many (a stack: its count), and the rounds in the magazines.
    const auto totals = [&] {
        std::map<std::uint32_t, std::uint64_t> sum;
        for (const K::EntityId id : world.Keys<PW::Item>()) {
            const PW::Stack* stack = world.Get<PW::Stack>(id);
            const PW::Magazine* magazine = world.Get<PW::Magazine>(id);
            sum[world.Get<PW::Item>(id)->definition] += stack != nullptr ? stack->count : 1;
            sum[~std::uint32_t{0}] += magazine != nullptr ? magazine->rounds : 0;
        }
        return sum;
    };
    const auto before = totals();
    std::mt19937 random(12);
    const auto pick = [&](const std::size_t of) { return static_cast<std::size_t>(random() % of); };
    int moved = 0;
    int put = 0;
    int taken = 0;
    int split = 0;
    int merged = 0;
    int swapped = 0;
    int dropped = 0;
    int stowed = 0;
    int chestPacks = 0;  // the items in a pack in the chest, over the rounds
    std::uint64_t request = 1000;
    for (int round = 0; round < 1000; ++round) {
        CAPTURE(round);
        std::vector<std::tuple<K::EntityId, std::uint64_t, PW::ItemOp>> asks;
        for (const K::EntityId player : players) {
            if (match.SearchOf(player).holder != kChest) UseChest(match, player);
            // What the player may name: the items in its own tree and in the chest's, and those trees' holders.
            std::vector<K::EntityId> items;
            std::vector<K::EntityId> holders{kChest, player};
            for (const K::EntityId id : world.Keys<PW::ItemIn>()) {
                K::EntityId outer = world.Get<PW::ItemIn>(id)->holder;
                while (const PW::ItemIn* in = world.Get<PW::ItemIn>(outer)) outer = in->holder;
                if (outer != kChest && outer != player) continue;
                items.push_back(id);
                if (world.Get<PW::Item>(id)->definition == match.pack) holders.push_back(id);
            }
            if (items.empty()) continue;
            const K::EntityId item = items[pick(items.size())];
            const std::size_t kind = pick(40);
            const PW::Stack* stack = world.Get<PW::Stack>(item);
            const K::EntityId holder = holders[pick(holders.size())];
            const auto slot = static_cast<std::uint32_t>(1 + pick(12));
            const PW::ItemOp op = kind == 0 ? Drop(item)
                                  : kind >= 32 ? Stow(item, holder, kind >= 36 && stack != nullptr ? static_cast<std::uint32_t>(pick(stack->count)) : 0)
                                  : kind < 10 && stack != nullptr ? Split(item, holder, slot, static_cast<std::uint32_t>(1 + pick(stack->count)))
                                                                  : Move(item, holder, slot);
            asks.emplace_back(player, ++request, op);
        }
        if (asks.empty()) continue;
        // Where each asked item and what lies in its new slot were.
        std::vector<std::pair<std::optional<PW::ItemIn>, K::EntityId>> were;
        for (const auto& [player, number, op] : asks) {
            const PW::ItemIn* in = world.Get<PW::ItemIn>(op.item);
            were.emplace_back(in != nullptr ? std::optional<PW::ItemIn>{*in} : std::nullopt, op.slot == 0 ? 0 : SlotOf(world, op.holder, op.slot));
        }
        const std::vector<PW::ItemRequestResult> results = match.AskAll(asks);

        for (std::size_t i = 0; i < asks.size(); ++i) {
            const auto& [player, number, op] = asks[i];
            const auto result = std::find_if(results.begin(), results.end(), [&, asked = number](const PW::ItemRequestResult& one) { return one.request == asked; });
            REQUIRE(result != results.end());
            if (result->refused || !were[i].first) continue;
            const PW::ItemIn* now = world.Get<PW::ItemIn>(op.item);
            const PW::ItemIn* there = were[i].second != 0 ? world.Get<PW::ItemIn>(were[i].second) : nullptr;
            ++moved;
            if (op.kind == PW::ItemOpKind::Stow) ++stowed;
            else if (op.kind == PW::ItemOpKind::Drop) ++dropped;
            else if (op.kind == PW::ItemOpKind::Split) ++split;
            else if (there != nullptr && were[i].second != op.item && *there == *were[i].first) ++swapped;
            else if (there != nullptr && were[i].second != op.item) ++merged;
            else if (now != nullptr && now->holder == kChest && were[i].first->holder != kChest) ++put;
            else if (now != nullptr && now->holder != kChest && were[i].first->holder == kChest) ++taken;
        }

        REQUIRE_MESSAGE(totals() == before, "[pvp-chest-conservation] as much of each as before");
        std::set<std::pair<K::EntityId, std::uint32_t>> places;
        for (const K::EntityId id : world.Keys<PW::Item>()) {
            const PW::ItemIn* in = world.Get<PW::ItemIn>(id);
            REQUIRE_MESSAGE((in != nullptr) != (world.Get<PW::OnGround>(id) != nullptr), "[pvp-chest-conservation] one place, item " << id);
            if (in == nullptr) continue;
            REQUIRE_MESSAGE(places.insert({in->holder, in->slot}).second, "[pvp-chest-conservation] a slot with two items, " << in->holder << " " << in->slot);
            REQUIRE_MESSAGE((in->holder == kChest || world.Get<PW::PlayerBody>(in->holder) != nullptr || world.Get<PW::Item>(in->holder) != nullptr),
                            "[pvp-chest-conservation] a holder that is gone, item " << id);
            if (world.Get<PW::Item>(in->holder) == nullptr) continue;
            REQUIRE_MESSAGE(world.Get<PW::Item>(id)->definition != match.pack, "[pvp-pack-not-nested] a pack in a pack, item " << id);
            const PW::ItemIn* outer = world.Get<PW::ItemIn>(in->holder);
            chestPacks += outer != nullptr && outer->holder == kChest ? 1 : 0;
        }
        // What was dropped is picked up again, so the moves do not run out.
        for (const K::EntityId id : world.Keys<PW::OnGround>()) {
            if (world.Get<PW::OnGround>(id) != nullptr) match.Take(players[round % 2], id);
        }
    }
    // The random moves did each of these: a run in which all were refused would hold anything.
    MESSAGE("moved " << moved << " put " << put << " taken " << taken << " split " << split << " merged " << merged << " swapped " << swapped << " dropped " << dropped << " stowed " << stowed << " in the chest's packs " << chestPacks);
    for (const int count : {put, taken, split, merged, swapped, dropped, stowed, chestPacks}) CHECK(count >= 5);
}

TEST_CASE("world: loot chest: a Local World fills and searches a chest in the same way") {
    O::ProductDescription description;
    description.name = "pvp-solo-chest";
    ReadShippedMaps(description);
    description.worlds.push_back(WithItemDriver(Stepped(PW::LocalWorld({.content = KnownChest(kBefore), .arena = 0, .localUser = 9, .spawn = 0, .lootSeed = 11}))));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    K::World& world = GameWorld(*product);
    for (int i = 0; i < 4; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    const std::vector<Lying> filled = In(world, kChest);
    CHECK_MESSAGE((filled.size() == 4U && filled == Rolled(world, kChest)), "[pvp-chest-fill] the Local World fills it");
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    PW::PlayerInput ready;
    ready.present = 1;
    ready.Hold(PW::kHoldReady, true);
    for (int i = 0; i < 6; ++i) {
        world.Insert(player, ready);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    world.GetMut<PW::PlayerBody>(player)->feet = kFeet;
    REQUIRE(static_cast<bool>(product->RunFrame()));
    const PW::PlayerInput look = LookAtChest(world, player);
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    world.Insert(player, press);
    REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId first = SlotOf(world, kChest, 1);
    for (int i = 0; i < 120 && !world.Get<PW::Revealed>(player)->Has(kChest, first); ++i) {
        world.Insert(player, look);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    CHECK_MESSAGE(world.Get<PW::Searching>(player)->holder == kChest, "[pvp-chest-searchable] the local player searches it");
    CHECK_MESSAGE(world.Get<PW::Revealed>(player)->Has(kChest, first), "[pvp-chest-searchable] its first item is revealed");
    CHECK_MESSAGE(!world.Get<PW::Revealed>(player)->Has(kChest, SlotOf(world, kChest, 2)), "[pvp-chest-searchable] and only it");
    for (int i = 0; i < 200; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    CHECK_MESSAGE(In(world, kChest) == filled, "[pvp-chest-fill-once] nothing more comes");
}

TEST_CASE("world: loot chest: a scene's chest reads strictly, naming the object; its box, slots and table are in the scene digest, its color and its name are not") {
    const auto known = KnownChest(kBefore);  // held: the references below are into it
    const PW::GameContent& content = *known;
    const PW::SceneTables tables{.items = {content.weapons, content.items}, .loot = content.loot, .monsterSpawns = content.monsterSpawns};
    const auto text = [](const std::string& more, const std::string& color = "[0.4, 0.3, 0.2]") {
        return R"({"version": 1, "id": "room", "objects": [{"id": 501, "set": "chests", "data": {"at": [9.0, 0.0, 7.0], "yaw": 0.0, "size": [1.0, 0.6, 0.6], "color": )" +
               color + more + "}}]}";
    };
    const auto digest = [&](const std::string& scene) {
        std::string error;
        const auto read = PW::ParseScene(scene, content.kinds, tables, error);
        REQUIRE_MESSAGE(read.has_value(), error);
        return PW::SceneDigest(*read);
    };
    const auto refused = [&](const std::string& more, const std::string& what) {
        std::string error;
        CHECK_FALSE_MESSAGE(PW::ParseScene(text(more), content.kinds, tables, error).has_value(), "[pvp-chest-read] " << more);
        CHECK_MESSAGE((error.find(what) != std::string::npos && error.find("501") != std::string::npos), "[pvp-chest-read] expected '" << what << "' of 501, read: " << error);
    };
    const std::uint64_t base = digest(text(R"(, "slots": 4, "table": "known_crate")"));
    CHECK_MESSAGE(digest(text(R"(, "slots": 4, "table": "known_crate")", "[0.9, 0.9, 0.9]")) == base, "[pvp-chest-digest] the color is the picture's");
    CHECK_MESSAGE(digest(text(R"(, "slots": 5, "table": "known_crate")")) != base, "[pvp-chest-digest] how many slots");
    CHECK_MESSAGE(digest(text(R"(, "slots": 4, "table": "crate_weapon")")) != base, "[pvp-chest-digest] which table");
    CHECK_MESSAGE(digest(text(R"(, "slots": 4, "table": "known_crate", "reach": 2.0)")) != base, "[pvp-chest-digest] the reach");
    digest(text(R"(, "slots": 24, "table": "known_crate")"));
    CHECK_MESSAGE(digest(text(R"(, "slots": 4, "table": "known_crate", "name": "fridge")")) == base, "[pvp-holder-digest] the name is the picture's");
    digest(text(R"(, "slots": 4, "table": "known_crate", "name": ")" + std::string(32, 'z') + R"(")"));

    refused(R"(, "slots": 3, "table": "known_crate")", "table 'known_crate' can give 4 items, the chest has 3 slots");
    refused(R"(, "slots": 0, "table": "known_crate")", "slots is not 1 to 24");
    refused(R"(, "slots": 25, "table": "known_crate")", "slots is not 1 to 24");
    refused(R"(, "slots": 12, "table": "no_such")", "table 'no_such' is no loot table's id");
    refused(R"(, "slots": 12)", "table");
    refused(R"(, "table": "known_crate")", "slots");
    refused(R"(, "slots": 12, "table": "known_crate", "lock": 1)", "a loot chest takes no 'lock'");
    for (const std::string name : {R"("Fridge")", R"("冷蔵庫")", R"("a.b")"}) {
        refused(R"(, "slots": 12, "table": "known_crate", "name": )" + name, "is not only a to z, 0 to 9 and _");
    }
    refused(R"(, "slots": 12, "table": "known_crate", "name": "")", "name is 1 to 32 bytes");
    refused(R"(, "slots": 12, "table": "known_crate", "name": ")" + std::string(33, 'z') + R"(")", "name is 1 to 32 bytes");
    refused(R"(, "slots": 12, "table": "known_crate", "name": 3)", "name");
}
