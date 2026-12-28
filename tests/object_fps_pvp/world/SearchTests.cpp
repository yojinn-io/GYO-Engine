// A player searching a holder that is no player (world/Search.hpp, MoveItems in world/GroundItems.hpp, ShowPlayers;
// inventory-i4-search declaration 4), from outside: a Match with the shipped content, a pack laid on the ground before a
// player, E at it, the items revealed by the search rules; the requests a test puts in the ItemInbox; a Match and
// two Clients for what each connection is sent. The shipped pack has six pack slots; nails stack to 60.
#include <doctest/doctest.h>

#include "SearchTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Config.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "engine/net/Replication.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <variant>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

TEST_CASE("world: search: E at a pack on the ground starts a search; its items are revealed one by one, each its seconds apart, in slot order with a container's inside after the pack's own slots") {
    SearchMatch match;
    const std::uint32_t pouch = AddPouch(match.World());
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId inner = match.Put(pouch, bag, 1);
    const K::EntityId fifty = match.Put(match.nails, bag, 2, 50);
    const K::EntityId deep = match.Put(match.nails, inner, 1, 10);
    match.Run(3);
    match.Use(player, bag);
    REQUIRE_MESSAGE(match.World().Get<PW::OnGround>(bag) != nullptr, "[pvp-i4s-e-picks] a first E only starts the search: the pack stays");
    const PW::Searching started = match.SearchOf(player);
    CHECK_MESSAGE(started.holder == bag, "[pvp-i4s-start] the player searches the pack");
    CHECK_MESSAGE(match.RevealedTo(player).items.empty(), "[pvp-i4s-reveal-all] nothing is revealed at once");
    const std::uint64_t each = match.Each();
    std::vector<std::uint64_t> at;
    std::vector<K::EntityId> order;
    for (int step = 0; step < 400 && order.size() < 3; ++step) {
        match.Run(1);
        const std::vector<K::EntityId> now = ItemsOf(match.RevealedTo(player));
        if (now.size() > order.size()) {
            CHECK_MESSAGE(now.size() == order.size() + 1, "[pvp-i4s-reveal-all] one item a step at most");
            for (const K::EntityId item : now) {
                if (std::find(order.begin(), order.end(), item) == order.end()) order.push_back(item);
            }
            at.push_back(TickOf(match.World()));
        }
    }
    REQUIRE(order.size() == 3U);
    CHECK_MESSAGE((order == std::vector<K::EntityId>{inner, fifty, deep}), "[pvp-i4s-order] the pack's slots, then the pouch's");
    CHECK_MESSAGE((at[1] - at[0] == each && at[2] - at[1] == each), "[pvp-i4s-reveal-all] each its seconds apart");
    CHECK_MESSAGE(match.SearchOf(player).next == 0U, "nothing left: none waits");
    for (const K::EntityId item : order) CHECK(match.RevealedTo(player).Has(bag, item));
    CHECK_MESSAGE((match.World().Get<PW::ItemIn>(fifty)->holder == bag && match.World().Get<PW::ItemIn>(deep)->holder == inner),
                  "[pvp-i4s-items-stay] a search moves nothing");
    CHECK(match.World().Get<PW::Stack>(fifty)->count == 50U);

    // An empty pack: searched, nothing waits.
    const K::EntityId empty = match.Lay(match.pack, {5.5F, 0.0F, 5.0F});
    match.Run(3);
    match.Use(player, empty);
    CHECK_MESSAGE((match.SearchOf(player).holder == empty && match.SearchOf(player).next == 0U), "[pvp-i4s-start] an empty pack: searched, none waits");
}

TEST_CASE("world: search: a corpse's packs not worn are found last, after what it wears and what is in its worn one; until found, what is in them is not reached") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId corpse = match.LayCorpse(kBefore);
    // By slot the pockets come before the back.
    const K::EntityId spare = match.Put(match.pack, corpse, kPocket1);
    const K::EntityId box = match.Put(match.nails, corpse, kPocket1 + 1, 5);
    const K::EntityId worn = match.Put(match.pack, corpse, kBackpack);
    const K::EntityId inSpare = match.Put(match.nails, spare, 3, 10);
    const K::EntityId inWorn = match.Put(match.nails, worn, 1, 20);
    match.Run(3);
    match.UseCorpse(player, corpse);
    REQUIRE(match.SearchOf(player).holder == corpse);
    CHECK_MESSAGE((match.SearchOf(player).found == 0U && match.SearchOf(player).left == 5U), "[pvp-search-shut-packs] all in one search");
    std::vector<K::EntityId> order;
    for (int i = 0; i < 5; ++i) {
        if (i == 4) CHECK_MESSAGE(match.Ask(player, Move(inSpare, player, kPocket1)).refused == PW::ItemRefusal::NotRevealed, "[pvp-search-shut-hidden]");
        match.UntilRevealed(player);
        for (const K::EntityId item : ItemsOf(match.RevealedTo(player))) {
            if (std::ranges::find(order, item) == order.end()) order.push_back(item);
        }
    }
    CHECK_MESSAGE((order == std::vector<K::EntityId>{spare, box, worn, inWorn, inSpare}), "[pvp-search-shut-packs] last");
    CHECK_MESSAGE(match.RevealedTo(player).Done(corpse), "[pvp-search-shut-packs]");
    CHECK_MESSAGE(!match.Ask(player, Move(inSpare, player, kPocket1)).refused, "[pvp-search-shut-hidden] found: taken");
}

TEST_CASE("world: search: a search stops when the searcher dies, walks out of reach, begins another or the pack is picked up; dead or out of reach before all was revealed, it begins anew, after it all stays") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId first = match.Put(match.nails, bag, 1, 10);
    const K::EntityId second = match.Put(match.nails, bag, 2, 20);
    const K::EntityId third = match.Put(match.nails, bag, 3, 30);
    const K::EntityId other = match.Lay(match.pack, {5.3F, 0.0F, 5.0F});
    match.Run(3);
    match.Use(player, bag);
    match.UntilRevealed(player);
    REQUIRE(match.RevealedTo(player).Has(bag, first));

    // Out of reach before all was revealed: stopped, and what was revealed goes; back and E again, from the first item.
    const auto leaveAndReturn = [&] {
        match.World().GetMut<PW::PlayerBody>(player)->feet = {4.5F, 0.0F, 1.0F};
        match.Run(2);
        CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-i4s-no-reach-stop] out of reach");
        match.World().GetMut<PW::PlayerBody>(player)->feet = kFeet;
        match.Run(2);
    };
    leaveAndReturn();
    CHECK_MESSAGE(!match.RevealedTo(player).Has(bag, first), "[pvp-stop-away] not done: what was revealed goes");
    match.Use(player, bag);
    match.UntilRevealed(player);
    CHECK_MESSAGE(ItemsOf(match.RevealedTo(player)) == std::vector<K::EntityId>{first}, "[pvp-stop-away] from the first");

    // Another search begun: this one stops.
    match.Use(player, other);
    CHECK_MESSAGE(match.SearchOf(player).holder == other, "[pvp-i4s-switch] E at another pack searches that one");
    CHECK_MESSAGE(!match.RevealedTo(player).Has(bag, first), "[pvp-stop-another] not done: begun anew the next time");
    match.Use(player, bag);
    match.UntilRevealed(player);
    REQUIRE((match.SearchOf(player).holder == bag && match.RevealedTo(player).Has(bag, first)));

    // Dead: stopped.
    match.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Dead;
    match.World().GetMut<PW::PlayerCombat>(player)->respawnTick = ~std::uint64_t{0};  // no respawn in the meantime
    match.Run(2);
    CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-i4s-no-death-stop] dead");
    CHECK_MESSAGE(!match.RevealedTo(player).Has(bag, first), "[pvp-stop-death] not done: begun anew the next time");
    match.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Alive;
    match.Run(2);

    // Out of reach after all was revealed: stopped, and all of it stays; back and E again, nothing is waited for.
    match.Use(player, bag);
    for (int i = 0; i < 3; ++i) match.UntilRevealed(player);
    match.Run(1);
    leaveAndReturn();
    CHECK_MESSAGE((ItemsOf(match.RevealedTo(player)) == std::vector<K::EntityId>{first, second, third}), "[pvp-i4s-forget] done: it stays");
    CHECK_MESSAGE(match.Ask(player, Move(first, player, kPocket1)).refused == PW::ItemRefusal::OutOfReach,
                  "[pvp-i4s-reach-any-search] the search stopped: what was revealed is seen, not reached");

    // Picked up by another: stopped, and what was revealed under it forgotten.
    match.Use(player, bag);
    CHECK_MESSAGE(match.SearchOf(player).next == 0U, "[pvp-i4s-forget] nothing is left to wait for");
    REQUIRE((match.SearchOf(player).holder == bag && match.RevealedTo(player).Has(bag, first)));
    const K::EntityId taker = match.Carrying({}, {4.0F, 0.0F, 4.2F});
    match.Run(2);
    match.Use(taker, bag);
    REQUIRE_MESSAGE(match.World().Get<PW::OnGround>(bag) != nullptr, "[pvp-i4s-e-picks] the taker's E only searches");
    match.PickUp(taker, bag);
    REQUIRE_MESSAGE(match.World().Get<PW::ItemIn>(bag) != nullptr, "[pvp-i4s-e-picks-whole] held, it picks the pack up");
    CHECK_MESSAGE((match.World().Get<PW::ItemIn>(bag)->holder == taker && match.World().Get<PW::ItemIn>(first)->holder == bag),
                  "[pvp-i4s-e-picks-whole] whole, with what is inside it");
    match.Run(2);
    CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-i4s-no-gone-stop] the pack picked up: the search stops");
    CHECK_MESSAGE(!match.RevealedTo(player).Has(bag, first), "[pvp-i4s-keep-root] what was revealed under it is forgotten");
    CHECK(match.SearchOf(taker).holder == 0U);

    // Dropped again: searched anew from its first item.
    REQUIRE_FALSE(match.Ask(taker, Drop(bag)).refused);
    match.World().GetMut<PW::PlayerBody>(taker)->feet = {4.0F, 0.0F, 1.0F};
    match.Run(2);
    match.Use(player, bag);
    REQUIRE(match.SearchOf(player).holder == bag);
    match.UntilRevealed(player);
    CHECK_MESSAGE(ItemsOf(match.RevealedTo(player)) == std::vector<K::EntityId>{first}, "[pvp-i4s-keep-root] dropped again: from the start");
}

// The user's 2026-12-24: the page closed on a search not done, the next begins anew; one done need not be repeated.
TEST_CASE("world: search: the page left before all is revealed: the search begins anew, for that player and holder alone; left after, all stays; E of the same step begins the new one") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId other = match.Carrying({}, {4.0F, 0.0F, 4.2F});
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId first = match.Put(match.nails, bag, 1, 10);
    const K::EntityId second = match.Put(match.nails, bag, 2, 20);
    const K::EntityId small = match.Lay(match.pack, {5.3F, 0.0F, 5.0F});
    const K::EntityId only = match.Put(match.nails, small, 1, 30);
    match.Run(3);
    match.Use(player, small);
    match.UntilRevealed(player);
    REQUIRE(match.RevealedTo(player).Has(small, only));
    match.StopSearch(player, small);
    CHECK_MESSAGE((match.SearchOf(player).holder == small && match.RevealedTo(player).Has(small, only)), "[pvp-stop-done] all revealed: it stays");
    // Another item put there since waits to be revealed: that ends nothing found before.
    const K::EntityId added = match.Put(match.nails, small, 2, 5);
    match.Run(2);
    REQUIRE(match.SearchOf(player).next != 0U);
    match.StopSearch(player, small);
    CHECK_MESSAGE(match.RevealedTo(player).Has(small, only), "[pvp-stop-done-added] what was found stays");
    match.UntilRevealed(player);
    REQUIRE(match.RevealedTo(player).Has(small, added));

    match.Use(player, bag);
    match.Use(other, bag);
    match.UntilRevealed(player);
    match.Run(4);  // the other's E came a few steps later
    REQUIRE((match.RevealedTo(player).Has(bag, first) && match.SearchOf(player).left == 1U && match.RevealedTo(other).Has(bag, first)));
    match.StopSearch(player, bag);
    CHECK_MESSAGE(match.SearchOf(player) == PW::Searching{}, "[pvp-stop-ends] the search ended");
    CHECK_MESSAGE((ItemsOf(match.RevealedTo(player)) == std::vector<K::EntityId>{only, added}), "[pvp-stop-forgets] what it had revealed goes, another holder's stays");
    CHECK_MESSAGE((match.SearchOf(other).holder == bag && match.RevealedTo(other).Has(bag, first)), "[pvp-stop-own] the other's goes on");

    // Again: from the first item, after its seconds.
    match.Use(player, bag);
    CHECK_MESSAGE((match.SearchOf(player).found == 0U && match.SearchOf(player).left == 2U), "[pvp-stop-forgets] nothing found yet");
    match.UntilRevealed(player);
    CHECK_MESSAGE((match.RevealedTo(player).Has(bag, first) && !match.RevealedTo(player).Has(bag, second)), "[pvp-stop-forgets] from the first");

    // Left, and E again before the next step: the search that begins is the new one, not ended by the old one's stop.
    match.StopSearch(player, bag, true);
    CHECK_MESSAGE((match.SearchOf(player).holder == bag && match.SearchOf(player).next != 0U), "[pvp-stop-before-e] searched again");
    CHECK_MESSAGE((match.SearchOf(player).found == 0U && !match.RevealedTo(player).Has(bag, first)), "[pvp-stop-before-e] anew");
    for (int i = 0; i < 600 && match.SearchOf(player).next != 0U; ++i) match.Run(1);
    CHECK((match.RevealedTo(player).Has(bag, first) && match.RevealedTo(player).Has(bag, second)));
    REQUIRE_MESSAGE(match.RevealedTo(player).Done(bag), "[pvp-stop-done-at-once] in the step of the last");
    match.TakeAndDropInOneStep(other, bag);
    CHECK_MESSAGE(!match.RevealedTo(player).Done(bag), "[pvp-stop-done-anew] taken by another and dropped: searched anew");
}

// The user's 2026-12-25 (「我自己丟的背包還需要調查」): what one carried and put down one knows.
TEST_CASE("world: search: own drop: a pack a player drops, all in it is known to it, and searched for by another; what another puts there since is searched for alone") {
    SearchMatch match;
    const std::uint32_t pouch = AddPouch(match.World());
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId other = match.Carrying({}, {4.0F, 0.0F, 4.2F});
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId inner = match.Put(pouch, bag, 1);
    const K::EntityId deep = match.Put(match.nails, inner, 1, 10);
    const K::EntityId flat = match.Put(match.nails, bag, 2, 20);
    match.Run(3);
    match.PickUp(player, bag);
    REQUIRE(match.World().Get<PW::ItemIn>(bag) != nullptr);
    match.Run(3);
    REQUIRE_FALSE(match.Ask(player, Drop(bag)).refused);
    REQUIRE(match.World().Get<PW::OnGround>(bag) != nullptr);
    const auto knowsAll = [&] {
        const PW::Revealed& known = match.RevealedTo(player);
        return known.Has(bag, inner) && known.Has(bag, deep) && known.Has(bag, flat) && known.Done(bag);
    };
    CHECK_MESSAGE(knowsAll(), "[pvp-own-drop-known] what is in the pouch too");
    CHECK_MESSAGE((match.RevealedTo(other).items.empty() && !match.RevealedTo(other).Done(bag)), "[pvp-own-drop-own] to its dropper alone");
    match.Run(2);
    SUBCASE("opened as it was dropped") {
        match.Use(player, bag);
        CHECK_MESSAGE((match.SearchOf(player).holder == bag && match.SearchOf(player).next == 0U), "[pvp-own-drop-known] opened: none waits");
        CHECK(knowsAll());
        // Another: one by one, from the first.
        match.Use(other, bag);
        CHECK_MESSAGE((match.SearchOf(other).next != 0U && match.SearchOf(other).left == 3U), "[pvp-own-drop-own] another searches for it");
    }
    SUBCASE("something put there before its dropper first opens it") {
        // Before: opened, a search with none waiting is done of itself. What is new alone is searched for, and the page
        // left meanwhile ends nothing known.
        const K::EntityId added = match.Put(match.nails, bag, 3, 5);
        match.Use(player, bag);
        CHECK_MESSAGE((match.SearchOf(player).next != 0U && match.SearchOf(player).left == 1U), "[pvp-own-drop-added] what is new alone");
        match.StopSearch(player, bag);
        CHECK_MESSAGE(knowsAll(), "[pvp-own-drop-done] left before it was found: the rest stays known");
        match.UntilRevealed(player);
        CHECK_MESSAGE(match.RevealedTo(player).Has(bag, added), "[pvp-own-drop-added]");
    }
}

TEST_CASE("world: search: own drop: picked up by another and dropped, known to that one alone; also taken and dropped in one step") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId other = match.Carrying({}, {4.0F, 0.0F, 4.2F});
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId first = match.Put(match.nails, bag, 1, 10);
    match.Put(match.nails, bag, 2, 20);
    match.Run(3);
    const auto knows = [&](const K::EntityId who) { return match.RevealedTo(who).Has(bag, first) && match.RevealedTo(who).Done(bag); };
    const auto nothing = [&](const K::EntityId who) { return match.RevealedTo(who).items.empty() && !match.RevealedTo(who).Done(bag); };
    // In the middle of its own search: taken and dropped in that step, the search ends and all is known.
    match.Use(player, bag);
    REQUIRE(match.SearchOf(player).next != 0U);
    REQUIRE_FALSE(match.TakeAndDropInOneStep(player, bag).refused);
    CHECK_MESSAGE(knows(player), "[pvp-own-drop-one-step] dropped in the step it was taken");
    CHECK(match.SearchOf(player).holder == 0U);

    SUBCASE("in one step") {
        REQUIRE_FALSE(match.TakeAndDropInOneStep(other, bag).refused);
    }
    SUBCASE("carried a while") {
        match.PickUp(other, bag);
        REQUIRE(match.World().Get<PW::ItemIn>(bag) != nullptr);
        CHECK_MESSAGE(nothing(player), "[pvp-own-drop-taken] once another has it");
        REQUIRE_FALSE(match.Ask(other, Drop(bag)).refused);
    }
    CHECK_MESSAGE(knows(other), "[pvp-own-drop-taken] who dropped it last");
    CHECK_MESSAGE(nothing(player), "[pvp-own-drop-taken] not who did before");
    match.Run(2);
    match.Use(player, bag);
    CHECK_MESSAGE((match.SearchOf(player).next != 0U && match.SearchOf(player).left == 2U), "[pvp-own-drop-taken] from the first");
}

TEST_CASE("world: search: own drop: a pouch dropped out of a pack searched is not known: what is in it was not shown") {
    SearchMatch match;
    const std::uint32_t pouch = AddPouch(match.World());
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId inner = match.Put(pouch, bag, 1);
    const K::EntityId deep = match.Put(match.nails, inner, 1, 10);
    match.Run(3);
    match.Use(player, bag);
    match.UntilRevealed(player);
    REQUIRE((match.RevealedTo(player).Has(bag, inner) && !match.RevealedTo(player).Has(bag, deep)));
    REQUIRE_FALSE(match.Ask(player, Drop(inner)).refused);
    REQUIRE(match.World().Get<PW::OnGround>(inner) != nullptr);
    CHECK_MESSAGE((!match.RevealedTo(player).Has(inner, deep) && !match.RevealedTo(player).Done(inner)), "[pvp-own-drop-carried] not carried");
}

TEST_CASE("world: search: a pack picked up and dropped in the same step lies on the ground; every search of it stops") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId taker = match.Carrying({}, {4.0F, 0.0F, 4.2F});
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId first = match.Put(match.nails, bag, 1, 10);
    match.Put(match.nails, bag, 2, 20);
    match.Run(3);
    match.Use(player, bag);
    match.UntilRevealed(player);
    match.UntilRevealed(player);
    REQUIRE((match.RevealedTo(player).Has(bag, first) && match.RevealedTo(player).Done(bag)));  // done: its stopping alone forgets nothing
    match.Use(taker, bag);
    REQUIRE(match.SearchOf(taker).holder == bag);

    CHECK_MESSAGE(!match.TakeAndDropInOneStep(taker, bag).refused, "[pvp-i4s-drop-taken] the drop of what the step took off the ground is carried out");
    CHECK_MESSAGE((match.World().Get<PW::OnGround>(bag) != nullptr && match.World().Get<PW::ItemIn>(bag) == nullptr &&
                   match.World().Get<PW::ItemIn>(first) != nullptr && match.World().Get<PW::ItemIn>(first)->holder == bag),
                  "[pvp-i4s-drop-taken] the pack lies on the ground, not also held, with what is inside it");
    // It lies on the ground again, its own outermost holder and searchable: only that it was taken off tells.
    CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-i4s-no-gone-stop] taken off the ground: the search of it stops");
    CHECK_MESSAGE(!match.RevealedTo(player).Has(bag, first), "[pvp-i4s-keep-root] what was revealed under it is forgotten");
    CHECK(match.SearchOf(taker).holder == 0U);
}

TEST_CASE("world: search: a pack picked up and dropped back where it lay in the same step: every search of it stops") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, {3.9F, 0.0F, 4.6F});
    // Straight behind the pack by the drop distance, facing it (yaw 0, as the pack lies): its drop lands where it lay.
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const K::EntityId taker = match.Carrying({}, kBefore - Math::Vec3{0.0F, 0.0F, rules.tables.groundItems.dropDistance});
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId first = match.Put(match.nails, bag, 1, 10);
    match.Put(match.nails, bag, 2, 20);
    match.Run(3);
    match.Use(player, bag);
    match.UntilRevealed(player);
    match.UntilRevealed(player);
    REQUIRE((match.RevealedTo(player).Has(bag, first) && match.RevealedTo(player).Done(bag)));  // as above
    match.Use(taker, bag);
    REQUIRE(match.SearchOf(taker).holder == bag);
    const PW::OnGround lay = *match.World().Get<PW::OnGround>(bag);

    REQUIRE_FALSE(match.TakeAndDropInOneStep(taker, bag).refused);
    REQUIRE_MESSAGE((match.World().Get<PW::OnGround>(bag) != nullptr && *match.World().Get<PW::OnGround>(bag) == lay),
                    "the pack lies where it lay: nothing about it on the ground changed");
    // Searchable, within reach, its own outermost holder: only that it was taken off tells.
    CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-i4s-no-gone-stop] taken off the ground: the search of it stops");
    CHECK_MESSAGE(!match.RevealedTo(player).Has(bag, first), "[pvp-i4s-keep-root] what was revealed under it is forgotten");
    CHECK(match.SearchOf(taker).holder == 0U);
}

TEST_CASE("world: search: a pack searched that does not fit is not picked up; the search goes on") {
    SearchMatch match;
    std::vector<PW::CarriedItem> carried{Entry("pack_basic", "backpack", 0, 0)};
    for (int n = 1; n <= 6; ++n) carried.push_back(Entry("nail_ammo", "pocket_" + std::to_string(n), 0, 60));
    const K::EntityId player = match.Carrying(carried, kFeet);
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId first = match.Put(match.nails, bag, 1, 10);
    const K::EntityId second = match.Put(match.nails, bag, 2, 20);
    match.Run(3);
    match.Use(player, bag);
    match.UntilRevealed(player);
    REQUIRE(match.RevealedTo(player).Has(bag, first));
    match.PickUp(player, bag);
    REQUIRE_MESSAGE(match.World().Get<PW::OnGround>(bag) != nullptr, "the back and the pockets are taken: the pack does not fit");
    CHECK_MESSAGE(match.SearchOf(player).holder == bag, "[pvp-i4s-e-no-room] the search goes on");
    CHECK_MESSAGE(match.RevealedTo(player).Has(bag, first), "[pvp-i4s-e-no-room] what was revealed stays");
    match.UntilRevealed(player);
    CHECK_MESSAGE(match.RevealedTo(player).Has(bag, second), "[pvp-i4s-e-no-room] and reveals the next");
}

// The user's 2026-12-24: E alone searches, however often; only a pickup asked for (E held at the Client) picks a pack up.
TEST_CASE("world: search: E at the pack searched never picks it up; a pickup takes it whole, searched or not; at a corpse it does nothing") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId first = match.Put(match.nails, bag, 1, 10);
    match.Put(match.nails, bag, 2, 20);
    match.Run(3);
    match.Use(player, bag);
    match.UntilRevealed(player);
    const PW::Searching going = match.SearchOf(player);
    REQUIRE((going.holder == bag && going.next != 0U));
    for (int press = 0; press < 3; ++press) {
        match.Use(player, bag);
        REQUIRE_MESSAGE(match.World().Get<PW::OnGround>(bag) != nullptr, "[pvp-open-e-never-picks] E again and again: it lies there");
    }
    CHECK_MESSAGE(match.SearchOf(player) == going, "[pvp-open-e-never-picks] and the search goes on, not begun anew");

    SUBCASE("searched") {}
    SUBCASE("not searched by the one who takes it") {
        match.World().GetMut<PW::PlayerBody>(player)->feet = {4.5F, 0.0F, 1.0F};
        match.Run(2);
        match.World().GetMut<PW::PlayerBody>(player)->feet = kFeet;
        match.Run(2);
        REQUIRE(match.SearchOf(player).holder == 0U);
    }
    match.PickUp(player, bag);
    const PW::ItemIn* in = match.World().Get<PW::ItemIn>(bag);
    REQUIRE_MESSAGE(in != nullptr, "[pvp-open-pickup] picked up");
    CHECK_MESSAGE((in->holder == player && in->slot == kBackpack), "[pvp-open-pickup] put on");
    CHECK_MESSAGE(match.World().Get<PW::ItemIn>(first)->holder == bag, "[pvp-open-pickup] with what is in it");
    match.Run(1);
    CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-open-pickup] no search is left, nor begun");
    CHECK_MESSAGE(match.World().Get<PW::PickupRecord>(player)->tick != 0U, "[pvp-open-pickup] recorded: its Client hears of it");

    // An item that is no container: E's alone, so what lies behind a pack another took is not picked up in its place.
    const K::EntityId box = match.Lay(match.nails, kBefore);
    match.World().Insert(box, PW::Stack{10});
    match.Run(3);
    match.PickUp(player, box);
    CHECK_MESSAGE(match.World().Get<PW::OnGround>(box) != nullptr, "[pvp-open-pickup-container] nails: not held at");
    match.Use(player, box);
    REQUIRE_MESSAGE(match.World().Get<PW::OnGround>(box) == nullptr, "it was looked at: E picks it up");

    // Not an item on the ground: a pickup asks nothing of it.
    const K::EntityId corpse = match.LayCorpse({7.5F, 0.0F, 5.0F});
    match.Put(match.nails, corpse, kPocket1, 10);
    match.World().GetMut<PW::PlayerBody>(player)->feet = {7.5F, 0.0F, 4.0F};
    match.Run(3);
    const GYO::Engine::Transform::Transform* pose = match.World().Get<GYO::Engine::Transform::Transform>(corpse);
    REQUIRE(pose != nullptr);
    match.UseLooking(player, match.LookAtPoint(player, pose->translation), PW::kPressPickUp);
    CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-open-pickup-lying] a corpse is neither picked up nor searched");
    CHECK_MESSAGE(match.World().Get<PW::Corpse>(corpse) != nullptr, "[pvp-open-pickup-lying]");
}

// How far the search has come (Searching::found, left): what the inventory's bar shows of the whole holder.
TEST_CASE("world: search: how far a search has come counts what is found and what is left, an item taken since too, and begins anew where the search does") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId first = match.Put(match.nails, bag, 1, 10);
    for (std::uint32_t slot = 2; slot <= 4; ++slot) match.Put(match.nails, bag, slot, 10);
    match.Run(3);
    const auto count = [&] { return std::pair<int, int>{match.SearchOf(player).found, match.SearchOf(player).left}; };
    CHECK_MESSAGE((count() == std::pair<int, int>{0, 0}), "[pvp-open-count] not searching");
    match.Use(player, bag);
    REQUIRE(match.SearchOf(player).next != 0U);
    CHECK_MESSAGE((count() == std::pair<int, int>{0, 4}), "[pvp-open-count] begun");
    match.UntilRevealed(player);
    CHECK_MESSAGE((count() == std::pair<int, int>{1, 3}), "[pvp-open-count] one found");
    REQUIRE(!match.Ask(player, Move(first, player, kPocket1)).refused);
    match.UntilRevealed(player);
    CHECK_MESSAGE((count() == std::pair<int, int>{2, 2}), "[pvp-open-count-taken] the one taken stays counted: it does not go back");
    // Stopped before its end and begun again: nothing is found yet (the one taken is there no more).
    match.World().GetMut<PW::PlayerBody>(player)->feet = {4.5F, 0.0F, 1.0F};
    match.Run(2);
    CHECK_MESSAGE((count() == std::pair<int, int>{0, 0}), "[pvp-open-count] stopped");
    match.World().GetMut<PW::PlayerBody>(player)->feet = kFeet;
    match.Run(2);
    match.Use(player, bag);
    REQUIRE(match.SearchOf(player).next != 0U);
    CHECK_MESSAGE((count() == std::pair<int, int>{0, 3}), "[pvp-open-count] begun anew");
    for (int i = 0; i < 3; ++i) match.UntilRevealed(player);
    CHECK_MESSAGE((match.SearchOf(player).next == 0U && match.SearchOf(player).left == 0), "[pvp-open-count] nothing left");
    // An item put there after its end: what lies revealed is found already.
    match.Put(match.nails, bag, 1, 10);
    match.Run(2);
    CHECK_MESSAGE((count() == std::pair<int, int>{3, 1}), "[pvp-open-count] one more to find");
}

// The wire has a pickup's press and how far a search has come (the user's Q1, Q2): a program of before either does not play
// with one of now, whichever of the two it lacks -- its World is refused, the connection stays, nothing is misread.
TEST_CASE("world: search: a Client whose input, search or item request is of another version is refused by the Match; the same, not") {
    const auto refusedWith = [](const std::string& older) {
        const auto wrap = [older](O::WorldDescription world) {
            world.build = [inner = std::move(world.build), older](O::WorldSetup& setup) {
                inner(setup);
                setup.Prepare([older](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
                    N::NetWorldLink& link = *w.ResourceMut<N::NetWorldLink>();
                    auto registry = std::make_shared<N::NetRegistry>(*link.registry);
                    int changed = 0;
                    for (auto& entry : registry->components) {
                        if (entry->name != older) continue;
                        auto copy = std::make_shared<N::ComponentEntry>(*entry);
                        --copy->version;
                        entry = copy;
                        ++changed;
                    }
                    for (auto& entry : registry->clientMessages) {
                        if (entry->name != older) continue;
                        auto copy = std::make_shared<N::MessageEntry<PW::ItemRequest>>(static_cast<const N::MessageEntry<PW::ItemRequest>&>(*entry));
                        --copy->version;
                        entry = copy;
                        ++changed;
                    }
                    for (auto& entry : registry->inputs) {
                        if (entry->name != older) continue;
                        auto copy = std::make_shared<N::InputEntry>(*entry);
                        --copy->version;
                        entry = copy;
                        ++changed;
                    }
                    REQUIRE(changed == (older.empty() ? 0 : 1));
                    link.registry = registry;
                    return {};
                });
            };
            return world;
        };
        Session session(1, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {{1, {}}}, wrap);
        session.Frames(60);
        const bool seated = PlayerOf(session.Client(0), 1) != 0;
        N::NetService& service = *session.match->Buffer().Find<N::NetService>();
        const auto connections = service.Server()->ConnectionIds();
        REQUIRE_MESSAGE(connections.size() == 1U, "[pvp-open-versions] the connection stays");
        return std::pair<bool, bool>{!seated, service.Session(connections[0]).resyncsRefused != 0};
    };
    CHECK_MESSAGE((refusedWith("") == std::pair<bool, bool>{false, false}), "[pvp-open-versions] the same version plays");
    CHECK_MESSAGE((refusedWith("PlayerInput") == std::pair<bool, bool>{true, true}), "[pvp-open-versions] only the input's differs");
    CHECK_MESSAGE((refusedWith("Searching") == std::pair<bool, bool>{true, true}), "[pvp-open-versions] only the search's differs");
    CHECK_MESSAGE((refusedWith("ItemRequest") == std::pair<bool, bool>{true, true}), "[pvp-stow-version] only the request's differs");
}

TEST_CASE("world: search: what is revealed moves, splits and drops; what is not is NotRevealed; another's search reaches nothing of it") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId fifty = match.Put(match.nails, bag, 1, 50);
    const K::EntityId thirty = match.Put(match.nails, bag, 2, 30);
    const K::EntityId hidden = match.Put(match.gun, bag, 3);
    match.World().Insert(hidden, PW::Magazine{12});
    match.World().Insert(hidden, PW::WeaponTiming{});
    match.Run(3);
    const K::EntityId stranger = match.Carrying({}, {9.0F, 0.0F, 4.0F});
    CHECK_MESSAGE(match.Ask(player, Move(fifty, player, kPocket1)).refused == PW::ItemRefusal::OutOfReach, "[pvp-i4s-reach-any-search] not searching it");
    match.Use(player, bag);
    match.UntilRevealed(player);
    match.UntilRevealed(player);
    REQUIRE((match.RevealedTo(player).Has(bag, fifty) && match.RevealedTo(player).Has(bag, thirty) && !match.RevealedTo(player).Has(bag, hidden)));

    CHECK_MESSAGE(match.Ask(player, Move(hidden, player, kPrimary)).refused == PW::ItemRefusal::NotRevealed, "[pvp-i4s-take-unrevealed] not revealed");
    CHECK_MESSAGE(match.Ask(player, Drop(hidden)).refused == PW::ItemRefusal::NotRevealed, "[pvp-i4s-take-unrevealed] not revealed: not dropped either");
    CHECK_MESSAGE(match.Ask(stranger, Move(fifty, stranger, kPocket1)).refused == PW::ItemRefusal::OutOfReach,
                  "[pvp-i4s-reach-any-search] revealed to another: out of reach");
    CHECK_MESSAGE(!match.Ask(player, Move(fifty, player, kPocket1)).refused, "[pvp-i4s-take] a revealed item moves into the own tree");
    CHECK((match.World().Get<PW::ItemIn>(fifty)->holder == player && match.World().Get<PW::ItemIn>(fifty)->slot == kPocket1));
    CHECK_MESSAGE(match.Ask(player, Move(fifty, bag, 3)).refused == PW::ItemRefusal::NotRevealed,
                  "[pvp-i4s-put-on-unrevealed] the slot holds an item not revealed: not SlotTaken (nothing told of it)");
    CHECK(match.World().Get<PW::ItemIn>(fifty)->holder == player);
    CHECK_MESSAGE(!match.Ask(player, Split(thirty, player, kPocket1 + 1, 10)).refused, "[pvp-i4s-take] a revealed stack splits into the own tree");
    CHECK(match.CountOf(thirty) == 20U);
    CHECK(match.CountOf(match.InSlot(player, kPocket1 + 1)) == 10U);
    CHECK_MESSAGE(!match.Ask(player, Drop(thirty)).refused, "[pvp-i4s-take] a revealed item drops");
    CHECK(match.World().Get<PW::OnGround>(thirty) != nullptr);
    // The gun, revealed, taken into a weapon slot empty-handed: taken out (pvp-inventory-ui-layout declaration 11.8).
    match.UntilRevealed(player);
    REQUIRE(match.World().Get<PW::ActiveItem>(player)->slot == 0U);
    REQUIRE(!match.Ask(player, Move(hidden, player, kPrimary)).refused);
    match.Run(static_cast<int>(sim::TicksFor(2.0, static_cast<std::uint64_t>(kStep))));
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->slot == kPrimary, "[pvp-weapon-put-searched] in hand");
    // Another item of the pack put on one the player carries: that one goes into the pack, and the player knows of it.
    const K::EntityId mine = match.InSlot(player, kPocket1 + 1);
    const K::EntityId rifle = match.Put(*PW::FindItem(*match.World().Resource<PW::GameRules>(), "patchwood_ak"), bag, 4);
    match.Run(2);
    match.World().GetMut<PW::Revealed>(player)->Add(bag, rifle);
    REQUIRE_MESSAGE(!match.Ask(player, Move(rifle, player, kPocket1 + 1)).refused, "[pvp-swap-searched]");
    CHECK_MESSAGE((match.InSlot(player, kPocket1 + 1) == rifle && match.InSlot(bag, 4) == mine), "[pvp-swap-searched] each in the other's place");
    CHECK_MESSAGE(match.RevealedTo(player).Has(bag, mine), "[pvp-swap-searched] what went into the pack is revealed");
}

TEST_CASE("world: search: an item changing places does not go into a container not revealed to the player") {
    SearchMatch match;
    const std::uint32_t pouch = AddPouch(match.World());
    const K::EntityId player = match.Carrying({Entry("patchwood_ak", "pocket_1", 30, 0)}, kFeet);
    const K::EntityId ak = match.InSlot(player, kPocket1);
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId box = match.Put(match.nails, bag, 1, 10);
    match.Run(3);
    match.Use(player, bag);
    match.UntilRevealed(player);
    REQUIRE(match.RevealedTo(player).Has(bag, box));
    // As another searcher does by two requests: its pouch into the pack, then the box into the pouch.
    const K::EntityId inner = match.Put(pouch, bag, 2);
    match.World().Insert(box, PW::ItemIn{inner, 1});
    match.Run(1);
    REQUIRE((match.RevealedTo(player).Has(bag, box) && !match.RevealedTo(player).Has(bag, inner)));
    // Put there by a plain move, it is refused.
    REQUIRE(match.Ask(player, Move(ak, inner, 1)).refused == PW::ItemRefusal::NotRevealed);
    CHECK_MESSAGE(match.Ask(player, Move(box, player, kPocket1)).refused == PW::ItemRefusal::NotRevealed, "[pvp-swap-hidden-holder]");
    REQUIRE(!match.RevealedTo(player).Has(bag, inner));
    CHECK_MESSAGE(match.InSlot(player, kPocket1) == ak, "[pvp-swap-hidden-holder] nothing moves");
    // Once the pouch is revealed too, the two change places.
    match.World().GetMut<PW::Revealed>(player)->Add(bag, inner);
    CHECK_MESSAGE(!match.Ask(player, Move(box, player, kPocket1)).refused, "[pvp-swap-shown-holder]");
    CHECK_MESSAGE((match.InSlot(player, kPocket1) == box && match.InSlot(inner, 1) == ak), "[pvp-swap-shown-holder] each in the other's place");
}

TEST_CASE("world: search: what a player puts into the pack it searches is revealed to it, not to another searcher, whose search reveals it in turn; one item asked by two in one step goes to the smaller id") {
    SearchMatch match;
    const K::EntityId a = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 40)}, kFeet);
    const K::EntityId b = match.Carrying({}, {4.0F, 0.0F, 4.2F});
    const K::EntityId bag = match.Lay(match.pack, kBefore);
    const K::EntityId shared = match.Put(match.nails, bag, 1, 25);
    match.Run(3);
    match.Use(a, bag);
    match.Use(b, bag);
    match.UntilRevealed(a);
    match.UntilRevealed(b);
    REQUIRE((match.RevealedTo(a).Has(bag, shared) && match.RevealedTo(b).Has(bag, shared)));
    REQUIRE((match.SearchOf(a).next == 0U && match.SearchOf(b).next == 0U));

    const K::EntityId forty = match.InSlot(a, kPocket1);
    REQUIRE_FALSE_MESSAGE(match.Ask(a, Move(forty, bag, 4)).refused, "[pvp-i4s-put] a puts its nails into the pack");
    CHECK(match.World().Get<PW::ItemIn>(forty)->holder == bag);
    CHECK_MESSAGE(match.RevealedTo(a).Has(bag, forty), "[pvp-i4s-put-unrevealed] what a put is revealed to a");
    CHECK_MESSAGE(!match.RevealedTo(b).Has(bag, forty), "[pvp-i4s-reveal-shared] not to b");
    CHECK_MESSAGE(match.Ask(b, Move(forty, b, kPocket1)).refused == PW::ItemRefusal::NotRevealed, "[pvp-i4s-reveal-shared] b cannot take it yet");
    match.Run(1);
    REQUIRE_MESSAGE(match.SearchOf(b).next != 0U, "[pvp-i4s-new-item] b's search waits for the new item");
    match.UntilRevealed(b);
    CHECK_MESSAGE(match.RevealedTo(b).Has(bag, forty), "[pvp-i4s-new-item] b's search reveals it in turn");

    // b asks first, a (the smaller id) second; the step carries out the actors by ascending id.
    REQUIRE(a < b);
    const std::vector<PW::ItemRequestResult> results = match.AskAll({{b, 900, Move(shared, b, kPocket1)}, {a, 901, Move(shared, a, kPocket1)}});
    const auto resultOf = [&](const std::uint64_t request) {
        const auto found = std::find_if(results.begin(), results.end(), [&](const PW::ItemRequestResult& r) { return r.request == request; });
        REQUIRE(found != results.end());
        return *found;
    };
    CHECK_MESSAGE(!resultOf(901).refused, "[pvp-i4s-race] the smaller id takes it");
    CHECK_MESSAGE(resultOf(900).refused == PW::ItemRefusal::OutOfReach, "[pvp-i4s-race] the other finds it gone from the pack");
    CHECK(match.World().Get<PW::ItemIn>(shared)->holder == a);
    CHECK_MESSAGE(!match.RevealedTo(b).Has(bag, shared), "[pvp-i4s-keep-root] taken out of the pack: b forgets it under the pack");

    // Both ask their own rifle onto one item of the pack in one step: the first has it, the other moves nothing.
    REQUIRE((match.RevealedTo(a).Has(bag, forty) && match.RevealedTo(b).Has(bag, forty)));
    const std::uint32_t rifle = *PW::FindItem(*match.World().Resource<PW::GameRules>(), "patchwood_ak");
    const K::EntityId of[2] = {match.Put(rifle, a, kPocket1 + 1), match.Put(rifle, b, kPocket1 + 1)};
    match.Run(2);
    const std::vector<PW::ItemRequestResult> both = match.AskAll({{a, 902, Move(of[0], bag, 4)}, {b, 903, Move(of[1], bag, 4)}});
    CHECK_MESSAGE((!both[0].refused && both[1].refused == PW::ItemRefusal::NotRevealed), "[pvp-swap-one-step] what is there now is not told to b");
    CHECK_MESSAGE((match.InSlot(bag, 4) == of[0] && match.InSlot(a, kPocket1 + 1) == forty && match.InSlot(b, kPocket1 + 1) == of[1]), "[pvp-swap-one-step]");
}

TEST_CASE("world: search: a Local World searches in the same way") {
    O::ProductDescription description;
    description.name = "pvp-solo-search";
    ReadShippedMaps(description);
    description.worlds.push_back(WithItemDriver(Stepped(PW::LocalWorld({.content = ShippedContent(), .arena = 0, .localUser = 9, .spawn = 0}))));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    K::World& world = GameWorld(*product);
    for (int i = 0; i < 4; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    PW::PlayerInput ready;
    ready.present = 1;
    ready.Hold(PW::kHoldReady, true);
    for (int i = 0; i < 6; ++i) {
        world.Insert(player, ready);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    REQUIRE(world.Get<PW::Searching>(player) != nullptr);
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    const PW::PlayerBody body = *world.Get<PW::PlayerBody>(player);
    const Math::Vec3 ahead = sim::ViewDirection(body.yaw, 0.0F);
    const K::EntityId bag = 7'000'001;
    world.Insert(bag, PW::Item{*PW::FindItem(rules, "pack_basic")});
    world.Insert(bag, PW::OnGround{body.feet + ahead * 1.0F, 0.0F});
    const K::EntityId nails = 7'000'002;
    world.Insert(nails, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    world.Insert(nails, PW::ItemIn{bag, 1});
    world.Insert(nails, PW::Stack{20});
    for (int i = 0; i < 3; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    const Math::Vec3 centre = world.Get<PW::OnGround>(bag)->position + Math::Vec3{0.0F, 0.5F * rules.items[world.Get<PW::Item>(bag)->definition].ground.size.y, 0.0F};
    const Math::Vec3 d = centre - (body.feet + Math::Vec3{0.0F, sim::EyeHeight(rules.characters.Player().bodySize, false), 0.0F});
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = std::atan2(d.x, d.z);
    look.pitch = std::atan2(-d.y, std::sqrt(d.x * d.x + d.z * d.z));
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    world.Insert(player, press);
    REQUIRE(static_cast<bool>(product->RunFrame()));
    for (int i = 0; i < 120 && !world.Get<PW::Revealed>(player)->Has(bag, nails); ++i) {
        world.Insert(player, look);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    CHECK_MESSAGE(world.Get<PW::Searching>(player)->holder == bag, "[pvp-i4s-local] the local player searches the pack");
    CHECK_MESSAGE(world.Get<PW::Revealed>(player)->Has(bag, nails), "[pvp-i4s-local] and its item is revealed");
}

TEST_CASE("world: search: a Match and two Clients: what is revealed reaches only the searcher's Client, with its count; the search's state only its own") {
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, {}}, {2, {}}};
    Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, carried, &WithItemDriver);
    session.Frames(60);
    K::World& match = session.Match();
    const K::EntityId a = PlayerOf(match, 1);
    const K::EntityId b = PlayerOf(match, 2);
    REQUIRE((a != 0 && b != 0));
    match.GetMut<PW::PlayerBody>(a)->feet = kFeet;
    match.GetMut<PW::PlayerBody>(b)->feet = {5.3F, 0.0F, 4.2F};
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    const K::EntityId bag = 6'500'001;
    const K::EntityId first = 6'500'002;
    const K::EntityId second = 6'500'003;
    match.Insert(bag, PW::Item{*PW::FindItem(rules, "pack_basic")});
    match.Insert(bag, PW::OnGround{kBefore, 0.0F});
    match.Insert(first, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    match.Insert(first, PW::ItemIn{bag, 1});
    match.Insert(first, PW::Stack{25});
    match.Insert(second, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    match.Insert(second, PW::ItemIn{bag, 2});
    match.Insert(second, PW::Stack{35});
    session.Frames(20);
    K::World& seesA = session.Client(0);
    K::World& seesB = session.Client(1);
    REQUIRE(seesA.Get<PW::OnGround>(bag) != nullptr);
    CHECK_MESSAGE((seesA.Get<PW::Item>(first) == nullptr && seesB.Get<PW::Item>(first) == nullptr), "[pvp-i4s-show-all] on the ground: no one has its items");

    // A searches (E at it from its Client) until the first item is revealed to it.
    const PW::OnGround lying = *match.Get<PW::OnGround>(bag);
    const PW::PlayerBody& body = *match.Get<PW::PlayerBody>(a);
    const Math::Vec3 centre = lying.position + Math::Vec3{0.0F, 0.5F * rules.items[match.Get<PW::Item>(bag)->definition].ground.size.y, 0.0F};
    const Math::Vec3 d = centre - (body.feet + Math::Vec3{0.0F, sim::EyeHeight(rules.characters.Player().bodySize, false), 0.0F});
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = std::atan2(d.x, d.z);
    look.pitch = std::atan2(-d.y, std::sqrt(d.x * d.x + d.z * d.z));
    session.Frames(10, {look});
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    session.Frames(1, {press});
    for (int i = 0; i < 200 && !match.Get<PW::Revealed>(a)->Has(bag, first); ++i) session.Frames(1, {look});
    REQUIRE_MESSAGE(match.Get<PW::Revealed>(a)->Has(bag, first), "a's search revealed the first item");
    REQUIRE(!match.Get<PW::Revealed>(a)->Has(bag, second));
    // The next item is a search's seconds later (the shipped 0.5 s: far more steps than the link's delay).
    session.Frames(10, {look});
    REQUIRE(!match.Get<PW::Revealed>(a)->Has(bag, second));
    CHECK_MESSAGE((seesA.Get<PW::ItemIn>(first) != nullptr && seesA.Get<PW::ItemIn>(first)->holder == bag),
                  "[pvp-i4s-show-revealed] the searcher's Client has the revealed item");
    CHECK_MESSAGE((seesA.Get<PW::Stack>(first) != nullptr && seesA.Get<PW::Stack>(first)->count == 25U), "[pvp-i4s-show-revealed] with its count");
    CHECK_MESSAGE(seesA.Get<PW::Item>(second) == nullptr, "[pvp-i4s-show-all] not what is not revealed");
    CHECK_MESSAGE(seesB.Get<PW::Item>(first) == nullptr, "[pvp-i4s-reveal-shared] another's Client has nothing of it");
    REQUIRE_MESSAGE(seesA.Get<PW::Searching>(a) != nullptr, "[pvp-i4s-public-state] the searcher's Client has its search");
    CHECK(seesA.Get<PW::Searching>(a)->holder == bag);
    CHECK_MESSAGE(seesA.Get<PW::Revealed>(a) == nullptr, "[pvp-i4u-revealed-not-sent] what was revealed is sent as the items, not as a list");
    CHECK_MESSAGE((seesB.Get<PW::Searching>(a) == nullptr && seesB.Get<PW::Revealed>(a) == nullptr), "[pvp-i4s-public-state] another's Client has none of it");
}

TEST_CASE("world: search: the Match's limit on newly sent entities is match.json's") {
    std::string error;
    const auto config = PW::ReadMatchConfig(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(config.has_value(), error);
    CHECK_MESSAGE(config->spawnBytesPerTick == 2048U, "[pvp-i4s-spawn-budget] the shipped value");
    const auto adjust = [&](PW::WorldOptions& options) { options.spawnBytesPerTick = config->spawnBytesPerTick; };
    std::pair<N::MemoryLink, N::MemoryLink> links = N::MemoryLink::Pair({});
    auto clock = std::make_shared<N::NetTime>(0);
    auto product = BuildMatch(ShippedContent(), std::make_shared<N::MemoryLink>(links.first), std::make_shared<PW::Seats>(), [clock] { return *clock; }, 0,
                              {}, 60, Survival(), {}, LoadoutForUsers(), adjust);
    const N::NetWorldLink* link = GameWorld(*product).Resource<N::NetWorldLink>();
    REQUIRE(link != nullptr);
    CHECK_MESSAGE(link->spawnBytesPerTick == config->spawnBytesPerTick, "[pvp-i4s-spawn-budget] the Match's net is given it");

    // A limit set (any value; this one below what entering sends), entering's new entities wait for later ticks; none set,
    // none waits.
    const auto deferredWith = [](const std::uint32_t budget) {
        Session session(2, 2, 0, ShippedContent(), {}, 60, std::nullopt, ShippedContent(), Survival(), {}, {{1, {}}, {2, {}}}, {},
                        [budget](PW::WorldOptions& options) { options.spawnBytesPerTick = budget; });
        session.Frames(60);
        std::uint64_t deferred = 0;
        for (const K::EntityId id : session.Match().Keys<N::PeerLedger>()) deferred += session.Match().Get<N::PeerLedger>(id)->spawnsDeferred;
        return deferred;
    };
    CHECK_MESSAGE(deferredWith(256) > 0U, "[pvp-i4s-spawn-budget] with a limit, entering is sent over several ticks");
    CHECK(deferredWith(0) == 0U);
}
// ---- Corpses (inventory-i4-corpse-search declaration 4, 7.1): a corpse the test lays (LayCorpse), as LeaveOnCorpse
// leaves one -- the players' character, its items in the character's slots.

TEST_CASE("world: search: E at a corpse starts a search; its items are revealed in the dead's slot order, a pack's inside after the corpse's own slots; E again does nothing") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId corpse = match.LayCorpse(kBefore);
    const K::EntityId pack = match.Put(match.pack, corpse, kBackpack);
    const K::EntityId inPack = match.Put(match.nails, pack, 1, 30);
    const K::EntityId gun = match.Put(match.gun, corpse, kPrimary);
    const K::EntityId pocket = match.Put(match.nails, corpse, kPocket1, 60);
    match.Run(3);
    match.UseCorpse(player, corpse);
    REQUIRE_MESSAGE(match.SearchOf(player).holder == corpse, "[pvp-i4cs-corpse-not-searchable] E at a corpse searches it");
    CHECK(match.RevealedTo(player).items.empty());
    // E again while its first item is timed: nothing -- the search goes on as it was timed (not begun again).
    const std::uint64_t timed = match.SearchOf(player).next;
    REQUIRE(timed != 0U);
    match.UseCorpse(player, corpse);
    CHECK_MESSAGE((match.SearchOf(player).holder == corpse && match.SearchOf(player).next == timed),
                  "[pvp-i4cs-corpse-picked] E at the corpse searched: its timing goes on: " << match.SearchOf(player).next << " vs " << timed);
    CHECK(match.RevealedTo(player).items.empty());
    std::vector<K::EntityId> order;
    for (int i = 0; i < 4; ++i) {
        match.UntilRevealed(player);
        for (const K::EntityId item : ItemsOf(match.RevealedTo(player))) {
            if (std::find(order.begin(), order.end(), item) == order.end()) order.push_back(item);
        }
    }
    CHECK_MESSAGE((order == std::vector<K::EntityId>{gun, pocket, pack, inPack}), "[pvp-i4cs-corpse-not-searchable] the character's slots, then the pack's");
    CHECK(match.SearchOf(player).next == 0U);

    // E again at the corpse it searches: nothing -- nothing picked up, the search goes on.
    match.UseCorpse(player, corpse);
    CHECK_MESSAGE(match.SearchOf(player).holder == corpse, "[pvp-i4cs-corpse-picked] E at the corpse searched: the search goes on");
    CHECK_MESSAGE((match.World().Get<PW::ItemIn>(gun)->holder == corpse && match.World().Get<PW::ItemIn>(pack)->holder == corpse),
                  "[pvp-i4cs-corpse-picked] nothing is picked up");

    // A corpse with nothing on it: searched, nothing waits.
    const K::EntityId bare = match.LayCorpse({7.5F, 0.0F, 5.0F});
    match.World().GetMut<PW::PlayerBody>(player)->feet = {7.5F, 0.0F, 4.0F};
    match.Run(3);
    match.UseCorpse(player, bare);
    CHECK_MESSAGE((match.SearchOf(player).holder == bare && match.SearchOf(player).next == 0U), "an empty corpse: searched, none waits");
}

TEST_CASE("world: search: a corpse's search stops when the searcher dies, walks out of the rules' reach or begins another; what was revealed stays once all of it was") {
    SearchMatch match;
    const K::EntityId player = match.Carrying({}, kFeet);
    const K::EntityId corpse = match.LayCorpse(kBefore);
    const K::EntityId first = match.Put(match.nails, corpse, kPocket1, 10);
    const K::EntityId second = match.Put(match.nails, corpse, kPocket1 + 1, 20);
    const K::EntityId bag = match.Lay(match.pack, {5.3F, 0.0F, 5.0F});
    match.Run(3);
    match.UseCorpse(player, corpse);
    match.UntilRevealed(player);
    REQUIRE(match.RevealedTo(player).Has(corpse, first));

    // Beside the corpse, its eye midway between the rules' interaction reach and a ground item's from the box (the
    // corpse lies straight: its box's top edge on that side is the nearest): past the rules' reach -- the corpse has no
    // reach of its own. Stopped, not done: begun anew.
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    REQUIRE(rules.tables.interaction.reach < rules.tables.groundItems.reach);
    const float midway = 0.5F * (rules.tables.interaction.reach + rules.tables.groundItems.reach);
    const GYO::Engine::Transform::Transform& pose = *match.World().Get<GYO::Engine::Transform::Transform>(corpse);
    const Math::Vec3 half = std::get<GYO::Engine::Physics3d::Cuboid>(match.World().Get<GYO::Engine::Physics3d::Collider>(corpse)->shape).halfExtents;
    const float above = sim::EyeHeight(rules.characters.Player().bodySize, false) - (pose.translation.y + half.y);
    REQUIRE(above > 0.0F);
    const float beside = std::sqrt(midway * midway - above * above);
    match.World().GetMut<PW::PlayerBody>(player)->feet = {pose.translation.x + half.x + beside, 0.0F, pose.translation.z};
    match.Run(2);
    CHECK_MESSAGE(match.SearchOf(player).holder == 0U, "[pvp-i4cs-own-reach] out of the rules' reach");
    CHECK_MESSAGE(!match.RevealedTo(player).Has(corpse, first), "[pvp-stop-away] a corpse too");
    match.World().GetMut<PW::PlayerBody>(player)->feet = kFeet;
    match.Run(2);
    match.UseCorpse(player, corpse);
    match.UntilRevealed(player);
    match.UntilRevealed(player);
    CHECK((match.RevealedTo(player).Has(corpse, first) && match.RevealedTo(player).Has(corpse, second)));

    // Another search begun: this one stops.
    match.Use(player, bag);
    CHECK(match.SearchOf(player).holder == bag);
    match.UseCorpse(player, corpse);
    REQUIRE(match.SearchOf(player).holder == corpse);

    // Dead: stopped.
    match.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Dead;
    match.World().GetMut<PW::PlayerCombat>(player)->respawnTick = ~std::uint64_t{0};
    match.Run(2);
    CHECK(match.SearchOf(player).holder == 0U);
    CHECK_MESSAGE(match.RevealedTo(player).Has(corpse, first), "[pvp-stop-done] all of it was revealed: it stays");
}

TEST_CASE("world: search: from a corpse what is revealed moves, splits and drops, what is not is NotRevealed; what a player puts on it is revealed to it; its tree goes as deep as its player's did") {
    SearchMatch match;
    const std::uint32_t pouch = AddPouch(match.World());
    const K::EntityId player = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 40)}, kFeet);
    const K::EntityId corpse = match.LayCorpse(kBefore);
    const K::EntityId sixty = match.Put(match.nails, corpse, kPocket1, 60);
    const K::EntityId hidden = match.Put(match.gun, corpse, kPocket1 + 3);
    match.World().Insert(hidden, PW::Magazine{12});
    match.World().Insert(hidden, PW::WeaponTiming{});
    // A pack on the corpse's back with pouches nested to the deepest a player's tree goes (kMaxCarriedDepth): the nails
    // at the bottom are at depth 8 under the corpse as they were under its player.
    const K::EntityId pack = match.Put(match.pack, corpse, kBackpack);
    K::EntityId holder = pack;
    for (int i = 0; i < 6; ++i) holder = match.Put(pouch, holder, 1);
    const K::EntityId deepest = match.Put(match.nails, holder, 1, 5);
    match.Run(3);
    match.UseCorpse(player, corpse);
    match.UntilRevealed(player);
    REQUIRE(match.RevealedTo(player).Has(corpse, sixty));
    REQUIRE(!match.RevealedTo(player).Has(corpse, hidden));

    CHECK_MESSAGE(match.Ask(player, Move(hidden, player, kPrimary)).refused == PW::ItemRefusal::NotRevealed, "not revealed: not taken");
    CHECK_MESSAGE(!match.Ask(player, Split(sixty, player, kPocket1 + 1, 20)).refused, "a revealed stack splits into the own tree");
    CHECK(match.CountOf(sixty) == 40U);
    CHECK_MESSAGE(!match.Ask(player, Move(sixty, player, kPocket1 + 2)).refused, "a revealed item moves into the own tree");
    CHECK(match.World().Get<PW::ItemIn>(sixty)->holder == player);
    CHECK_MESSAGE(!match.Ask(player, Drop(sixty)).refused, "and drops");
    CHECK(match.World().Get<PW::OnGround>(sixty) != nullptr);
    const K::EntityId forty = match.InSlot(player, kPocket1);
    CHECK_MESSAGE(!match.Ask(player, Move(forty, corpse, kPocket1)).refused, "a player puts its nails on the corpse");
    CHECK(match.World().Get<PW::ItemIn>(forty)->holder == corpse);
    CHECK_MESSAGE(match.RevealedTo(player).Has(corpse, forty), "what it put there is revealed to it");

    for (int i = 0; i < 16 && !match.RevealedTo(player).Has(corpse, deepest); ++i) match.UntilRevealed(player);
    CHECK_MESSAGE(match.RevealedTo(player).Has(corpse, deepest), "[pvp-i4cs-corpse-depth-one] the corpse's tree from depth 0: the deepest item is revealed");
}

TEST_CASE("world: search: a corpse lies as a Sensor box a player reaches with the rules' reach: Interactable, no reach of its own, walked across") {
    SearchMatch match;
    const K::EntityId corpse = match.LayCorpse(kBefore, std::numbers::pi_v<float> / 2.0F);
    match.Run(3);
    K::World& world = match.World();
    REQUIRE_MESSAGE(world.Get<GYO::Engine::Physics3d::Collider>(corpse) != nullptr, "[pvp-i4cs-no-pose] the corpse has its box");
    CHECK(world.Get<GYO::Engine::Transform::Transform>(corpse) != nullptr);
    CHECK_MESSAGE(world.Get<PW::Sensor>(corpse) != nullptr, "[pvp-i4cs-not-sensor] a Sensor");
    CHECK_MESSAGE(world.Get<PW::Interactable>(corpse) != nullptr, "[pvp-i4cs-no-pose] Interactable");
    CHECK_MESSAGE(world.Get<PW::InteractionReach>(corpse) == nullptr, "[pvp-i4cs-own-reach] no reach of its own");

    // Walking straight across it (it lies across the way): nothing stops the body.
    const K::EntityId walker = match.Carrying({}, {4.5F, 0.0F, 3.0F});
    PW::PlayerInput forward;
    forward.present = 1;
    forward.forward = 1.0F;
    match.Steer(walker, forward);
    for (int i = 0; i < 240 && world.Get<PW::PlayerBody>(walker)->feet.z < 7.0F; ++i) match.Run(1);
    CHECK_MESSAGE(world.Get<PW::PlayerBody>(walker)->feet.z >= 7.0F, "[pvp-i4cs-not-sensor] the body walks across the corpse");
}

// The corpse's box holds the body lying there (declaration 4.3): every hit shape of its character's last pose dead
// (character::FinalDeathPose), placed where the corpse lies and as it faces (a yaw off the axes), is inside the box.
TEST_CASE("world: search: a corpse's box holds every hit shape of its character lying dead where it lies, as it faces") {
    SearchMatch match;
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    REQUIRE(rules.characters.Player().rig != nullptr);
    const float yaw = 0.7F;
    const K::EntityId corpse = match.LayCorpse(kBefore, yaw);
    match.Run(3);
    const GYO::Engine::Transform::Transform* pose = match.World().Get<GYO::Engine::Transform::Transform>(corpse);
    const GYO::Engine::Physics3d::Collider* box = match.World().Get<GYO::Engine::Physics3d::Collider>(corpse);
    REQUIRE((pose != nullptr && box != nullptr));
    const Math::Vec3 half = std::get<GYO::Engine::Physics3d::Cuboid>(box->shape).halfExtents;
    const Math::Quaternion back = Math::Conjugate(pose->rotation);
    const std::vector<object_fps_pvp::character::HitShape> shapes =
        object_fps_pvp::character::PlaceHitShapes(
            rules.characters.Player(), object_fps_pvp::character::FinalDeathPose(*rules.characters.Player().rig), kBefore, yaw);
    REQUIRE(!shapes.empty());
    constexpr float kSlack = 1e-3F;
    for (const object_fps_pvp::character::HitShape& shape : shapes) {
        for (const Math::Vec3 end : {shape.a, shape.b}) {
            const Math::Vec3 local = Math::Rotate(back, end - pose->translation);
            CHECK_MESSAGE((std::abs(local.x) + shape.radius <= half.x + kSlack && std::abs(local.y) + shape.radius <= half.y + kSlack &&
                           std::abs(local.z) + shape.radius <= half.z + kSlack),
                          "[pvp-i4cs-box-pose] a hit shape's end in the box: " << local.x << ", " << local.y << ", " << local.z << " r " << shape.radius);
        }
    }
}

// A Match and two Clients (declaration 7.1, the visibility section): what a corpse's search reveals reaches only the
// searcher's Client; what the searcher puts on the corpse (batch plan line 172) reaches its Client, not another's; what
// it takes from the corpse into its own slot is as a player's (I4-move's visibility: every Client has it, its count only
// the holder's).
TEST_CASE("world: search: a Match and two Clients: a corpse's revealed items, and what the searcher puts on it, reach only the searcher's Client") {
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried{{1, {Entry("nail_ammo", "pocket_1", 0, 40)}}, {2, {}}};
    Session session(2, 4, 0, ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, carried, &WithItemDriver);
    session.Frames(60);
    K::World& match = session.Match();
    const K::EntityId a = PlayerOf(match, 1);
    const K::EntityId b = PlayerOf(match, 2);
    REQUIRE((a != 0 && b != 0));
    match.GetMut<PW::PlayerBody>(a)->feet = kFeet;
    match.GetMut<PW::PlayerBody>(b)->feet = {5.3F, 0.0F, 4.2F};
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    K::EntityId mine = 0;
    for (const K::EntityId id : *match.Get<PW::HeldItems>(a)) {
        if (match.Get<PW::ItemIn>(id)->slot == kPocket1) mine = id;
    }
    REQUIRE(mine != 0);
    const K::EntityId corpse = 6'600'001;
    const K::EntityId first = 6'600'002;
    const K::EntityId second = 6'600'003;
    match.Insert(corpse, PW::Corpse{.character = 0, .user = 9'000, .at = kBefore, .yaw = 0.0F, .tick = TickOf(match)});
    match.Insert(first, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    match.Insert(first, PW::ItemIn{corpse, kPocket1});
    match.Insert(first, PW::Stack{25});
    match.Insert(second, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    match.Insert(second, PW::ItemIn{corpse, kPocket1 + 1});
    match.Insert(second, PW::Stack{35});
    // A pack in its last pocket, with nails in it.
    const K::EntityId shut = 6'600'004;
    const K::EntityId inShut = 6'600'005;
    match.Insert(shut, PW::Item{*PW::FindItem(rules, "pack_basic")});
    match.Insert(shut, PW::ItemIn{corpse, kPocket1 + 3});
    match.Insert(inShut, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    match.Insert(inShut, PW::ItemIn{shut, 1});
    match.Insert(inShut, PW::Stack{15});
    session.Frames(20);
    K::World& seesA = session.Client(0);
    K::World& seesB = session.Client(1);
    REQUIRE(seesA.Get<PW::Corpse>(corpse) != nullptr);
    CHECK_MESSAGE((seesA.Get<PW::Item>(first) == nullptr && seesB.Get<PW::Item>(first) == nullptr), "a corpse not searched: no one has its items");

    // A searches it (E at the middle of its box) until the first item is revealed to it.
    const GYO::Engine::Transform::Transform* pose = match.Get<GYO::Engine::Transform::Transform>(corpse);
    REQUIRE(pose != nullptr);
    const PW::PlayerInput look = LookFrom(kFeet + Math::Vec3{0.0F, sim::EyeHeight(rules.characters.Player().bodySize, false), 0.0F}, pose->translation);
    session.Frames(10, {look});
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    session.Frames(1, {press});
    for (int i = 0; i < 200 && !match.Get<PW::Revealed>(a)->Has(corpse, first); ++i) session.Frames(1, {look});
    REQUIRE_MESSAGE(match.Get<PW::Searching>(a)->holder == corpse, "a searches the corpse");
    REQUIRE_MESSAGE(match.Get<PW::Revealed>(a)->Has(corpse, first), "a's search revealed the first item");
    REQUIRE(!match.Get<PW::Revealed>(a)->Has(corpse, second));
    session.Frames(10, {look});
    REQUIRE(!match.Get<PW::Revealed>(a)->Has(corpse, second));
    CHECK_MESSAGE((seesA.Get<PW::ItemIn>(first) != nullptr && seesA.Get<PW::ItemIn>(first)->holder == corpse), "the searcher's Client has the revealed item");
    CHECK_MESSAGE(seesA.Get<PW::Item>(second) == nullptr, "not what is not revealed");
    CHECK_MESSAGE(seesB.Get<PW::Item>(first) == nullptr, "another's Client has nothing of it");

    // A puts its own nails on the corpse (the gap of batch plan line 172): its Client has them there, B's nothing of them
    // (B's had them while A held them in its slot).
    REQUIRE_MESSAGE(seesB.Get<PW::Item>(mine) != nullptr, "A's nails in its own slot: every Client has them");
    match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 1, Move(mine, corpse, kPocket1 + 2)});
    session.Frames(10, {look});
    REQUIRE(match.Get<PW::ItemIn>(mine)->holder == corpse);
    CHECK_MESSAGE((seesA.Get<PW::ItemIn>(mine) != nullptr && seesA.Get<PW::ItemIn>(mine)->holder == corpse),
                  "what the searcher put on the corpse reaches its Client there");
    CHECK_MESSAGE(seesB.Get<PW::Item>(mine) == nullptr, "another's Client has nothing of what was put there");

    // A takes the revealed item into its own pocket: a player's slot (every Client has it, held by A; its count only A's).
    match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{1, 0, 2, Move(first, a, kPocket1)});
    session.Frames(10, {look});
    REQUIRE(match.Get<PW::ItemIn>(first)->holder == a);
    CHECK_MESSAGE((seesA.Get<PW::ItemIn>(first) != nullptr && seesA.Get<PW::ItemIn>(first)->holder == a), "what it took is held by it at its Client");
    CHECK_MESSAGE((seesB.Get<PW::ItemIn>(first) != nullptr && seesB.Get<PW::ItemIn>(first)->holder == a), "another's Client has it held by A");
    CHECK_MESSAGE((seesA.Get<PW::Stack>(first) != nullptr && seesB.Get<PW::Stack>(first) == nullptr), "its count only A's Client");

    // The pack found, not yet what is in it: the searcher's Client has the pack alone; then both; another's, neither.
    const auto found = [&](const K::EntityId id) {
        for (int i = 0; i < 400 && !match.Get<PW::Revealed>(a)->Has(corpse, id); ++i) session.Frames(1, {look});
        REQUIRE(match.Get<PW::Revealed>(a)->Has(corpse, id));
        session.Frames(10, {look});
    };
    found(shut);
    REQUIRE(!match.Get<PW::Revealed>(a)->Has(corpse, inShut));
    CHECK_MESSAGE((seesA.Get<PW::Item>(shut) != nullptr && seesA.Get<PW::Item>(inShut) == nullptr), "[pvp-search-shut-sent] the pack, not what is in it");
    found(inShut);
    CHECK_MESSAGE((seesA.Get<PW::ItemIn>(inShut) != nullptr && seesA.Get<PW::ItemIn>(inShut)->holder == shut), "[pvp-search-shut-sent] found: what is in it");
    CHECK_MESSAGE((seesB.Get<PW::Item>(shut) == nullptr && seesB.Get<PW::Item>(inShut) == nullptr), "[pvp-search-shut-sent] another's Client has neither");
}

TEST_CASE("world: search: a Local World searches a corpse in the same way") {
    O::ProductDescription description;
    description.name = "pvp-solo-search-corpse";
    ReadShippedMaps(description);
    description.worlds.push_back(WithItemDriver(Stepped(PW::LocalWorld({.content = ShippedContent(), .arena = 0, .localUser = 9, .spawn = 0}))));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    K::World& world = GameWorld(*product);
    for (int i = 0; i < 4; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    PW::PlayerInput ready;
    ready.present = 1;
    ready.Hold(PW::kHoldReady, true);
    for (int i = 0; i < 6; ++i) {
        world.Insert(player, ready);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    const PW::PlayerBody body = *world.Get<PW::PlayerBody>(player);
    const Math::Vec3 ahead = sim::ViewDirection(body.yaw, 0.0F);
    const K::EntityId corpse = 7'100'001;
    world.Insert(corpse, PW::Corpse{.character = 0, .user = 9'000, .at = body.feet + ahead * 1.0F, .yaw = body.yaw, .tick = 0});
    const K::EntityId nails = 7'100'002;
    world.Insert(nails, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    world.Insert(nails, PW::ItemIn{corpse, kPocket1});
    world.Insert(nails, PW::Stack{20});
    for (int i = 0; i < 3; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    const GYO::Engine::Transform::Transform* pose = world.Get<GYO::Engine::Transform::Transform>(corpse);
    REQUIRE_MESSAGE(pose != nullptr, "[pvp-i4cs-no-pose] the Local World poses the corpse");
    const PW::PlayerInput look = LookFrom(body.feet + Math::Vec3{0.0F, sim::EyeHeight(rules.characters.Player().bodySize, false), 0.0F}, pose->translation);
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    world.Insert(player, press);
    REQUIRE(static_cast<bool>(product->RunFrame()));
    for (int i = 0; i < 120 && !world.Get<PW::Revealed>(player)->Has(corpse, nails); ++i) {
        world.Insert(player, look);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    CHECK_MESSAGE(world.Get<PW::Searching>(player)->holder == corpse, "the local player searches the corpse");
    CHECK_MESSAGE(world.Get<PW::Revealed>(player)->Has(corpse, nails), "and its item is revealed");
}
