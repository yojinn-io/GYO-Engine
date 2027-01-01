// The requests that move items between the World and outside it (world/ItemOps.hpp PutAway, TakeOut, Give;
// pvp-save-stash-anywhere declaration 3.1), from outside, as ItemRequestTests: a stash's and a merchant's side is the
// test's. What the World has and what an answer brings back are together what there was, whatever is asked.
#include <doctest/doctest.h>

#include "CarriedTestSupport.hpp"
#include "GateSupport.hpp"
#include "ItemTestSupport.hpp"

#include "object_fps_pvp/world/ItemRequests.hpp"

#include <algorithm>
#include <cstdint>
#include <random>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
using PW::ItemRefusal;

namespace {

using List = std::vector<PW::CarriedItem>;

constexpr std::uint32_t kSecondary = kPrimary + 1;

// A game whose players came with what they carry.
struct OutsideMatch final : ItemMatch {
    // Its own size of a stack: the counts below are of it, not of what is shipped.
    explicit OutsideMatch(const std::string& stage = "field", std::shared_ptr<const PW::GameContent> content = ShippedContent())
        : ItemMatch(std::move(content), 0, Stage(stage)) {
        PW::GameRules& rules = *World().ResourceMut<PW::GameRules>();
        for (const char* ammo : {"nail_ammo", "rifle_ammo"}) rules.items[*PW::FindItem(rules, ammo)].stack = 60;
    }

    PW::ItemAsked Asked(const K::EntityId actor, const std::uint64_t request, const PW::ItemOp& op, std::vector<PW::ItemPart> parts, List brought) {
        return {World().Get<PW::Owner>(actor)->userId, 0, request, op, false, std::move(parts), std::move(brought)};
    }
    // Puts them in one frame, runs until each is answered.
    std::vector<PW::ItemRequestResult> Outside(const std::vector<PW::ItemAsked>& asks) {
        const auto& results = World().Resource<ItemDriver>()->results;
        const std::size_t before = results.size();
        for (const PW::ItemAsked& ask : asks) World().ResourceMut<PW::ItemInbox>()->Put(ask);
        for (int frame = 0; frame < 30 && results.size() < before + asks.size(); ++frame) Run(1);
        REQUIRE_MESSAGE(results.size() == before + asks.size(), "each request is answered, once");
        Run(2);
        return {results.begin() + static_cast<std::ptrdiff_t>(before), results.end()};
    }
    PW::ItemRequestResult PutAway(const K::EntityId actor, std::vector<PW::ItemPart> parts) {
        return Outside({Asked(actor, ++number, {.kind = PW::ItemOpKind::PutAway}, std::move(parts), {})}).front();
    }
    static PW::ItemOp Out(const K::EntityId holder, const std::uint32_t slot) { return {PW::ItemOpKind::TakeOut, 0, holder, slot, 0}; }
    PW::ItemRequestResult TakeOut(const K::EntityId actor, PW::CarriedItem item, const K::EntityId holder = 0, const std::uint32_t slot = 0) {
        return Outside({Asked(actor, ++number, Out(holder, slot), {}, {std::move(item)})}).front();
    }
    PW::ItemRequestResult Give(const K::EntityId actor, List items) {
        return Outside({Asked(actor, ++number, {.kind = PW::ItemOpKind::Give}, {}, std::move(items))}).front();
    }
    PW::ItemRequestResult Trade(const K::EntityId actor, std::vector<PW::ItemPart> parts, List items) {
        return Outside({Asked(actor, ++number, {.kind = PW::ItemOpKind::Give}, std::move(parts), std::move(items))}).front();
    }
    // Full stacks of rifle rounds, wherever a pickup puts them, until there is no place left.
    void Fill(const K::EntityId actor) {
        while (!TakeOut(actor, Entry("rifle_ammo", "", 0, 60)).refused) {}
    }
    List Has(const K::EntityId player) { return PW::CarriedOf(World(), player); }
    // Every item in the World, held or on the ground.
    std::size_t Everything() {
        std::size_t count = 0;
        for (const K::EntityId id : World().Entities()) count += World().Get<PW::Item>(id) != nullptr ? 1 : 0;
        return count;
    }
};

// How many of an item there are in a list, in stacks and in what holds them.
std::uint32_t CountIn(const List& list, const std::string& item) {
    std::uint32_t count = 0;
    for (const PW::CarriedItem& each : list) count += (each.item == item ? std::max(each.count, 1U) : 0U) + CountIn(each.contents, item);
    return count;
}

// An open container a pocket takes, and another of its kind (none is shipped): not worn, so what is in it is seen wherever it is.
void AddBox(K::World& world) {
    PW::GameRules& rules = *world.ResourceMut<PW::GameRules>();
    sim::ItemDefinition box = rules.items[*PW::FindItem(rules, "pack_basic")];
    box.id = "box";
    box.slots = {"pocket", "pack"};
    box.container = {sim::EquipmentSlot{"b1", "pack"}, sim::EquipmentSlot{"b2", "pack"}};
    rules.items.push_back(box);
}

} // namespace

TEST_CASE("world: outside: an item put away leaves the World whole and comes back with the answer: its rounds, its count, what is in it") {
    OutsideMatch match;
    AddBox(match.World());
    const PW::CarriedItem box = Entry("box", "pocket_2", 0, 0, {Entry("nail_ammo", "b1", 0, 7), Entry("nailer_v2", "b2", 3, 0)});
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 50), box});
    const std::size_t all = match.Everything();
    PW::ItemRequestResult put = match.PutAway(player, {{match.InSlot(player, kPrimary)}});
    CHECK_MESSAGE((!put.refused && put.back == List{Entry("nailer_v2", "primary", 5, 0)}), "[pvp-stash-request] a gun with its rounds");
    CHECK_MESSAGE((match.Has(player) == List{Entry("nail_ammo", "pocket_1", 0, 50), box}), "[pvp-stash-request] the rest stays");
    CHECK_MESSAGE(match.Everything() == all - 1, "[pvp-stash-request] nowhere in the World");
    // What is in it named after it would go twice.
    const K::EntityId boxed = match.InSlot(player, kPocket1 + 1);
    put = match.PutAway(player, {{boxed}, {match.InSlot(boxed, 1)}});
    CHECK_MESSAGE((put.refused == ItemRefusal::Gone && put.back.empty() && match.Everything() == all - 1), "[pvp-stash-request] named twice");
    put = match.PutAway(player, {{match.InSlot(player, kPocket1 + 1)}});
    CHECK_MESSAGE((!put.refused && put.back == List{box}), "[pvp-stash-request] with what is in it");
    CHECK_MESSAGE(match.Everything() == all - 4, "[pvp-stash-request] and nothing of it left behind");
    CHECK(match.Has(player) == List{Entry("nail_ammo", "pocket_1", 0, 50)});
}

TEST_CASE("world: outside: several put away at once go all or none; of a stack the count asked, the rest stays") {
    OutsideMatch match;
    const List list = {Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 30), Entry("nail_ammo", "pocket_2", 0, 20),
                       Entry("pack_basic", "backpack", 0, 0, {Entry("rifle_ammo", "pack_1", 0, 9)})};
    const K::EntityId player = match.Carrying(list);
    const K::EntityId gun = match.InSlot(player, kPrimary);
    const K::EntityId thirty = match.InSlot(player, kPocket1);
    const K::EntityId twenty = match.InSlot(player, kPocket1 + 1);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const K::EntityId rifle = match.InSlot(pack, 1);
    const std::size_t all = match.Everything();
    const std::vector<std::pair<std::vector<PW::ItemPart>, ItemRefusal>> refused = {
        {{}, ItemRefusal::BadCount},
        {{{gun}, {thirty, 31}}, ItemRefusal::BadCount},
        {{{gun, 1}}, ItemRefusal::BadCount},
        {{{gun}, {987654321}}, ItemRefusal::Gone},
        {{{thirty, 10}, {thirty, 10}}, ItemRefusal::Gone},
        {{{gun}, {pack}}, ItemRefusal::NotEmpty},
        {{{rifle}, {pack}}, ItemRefusal::Gone},
    };
    for (const auto& [parts, why] : refused) {
        CAPTURE(static_cast<int>(why));
        CAPTURE(parts.size());
        const PW::ItemRequestResult put = match.PutAway(player, parts);
        CHECK_MESSAGE(put.refused == why, "[pvp-stash-request] " << (put.refused ? static_cast<int>(*put.refused) : -1));
        CHECK_MESSAGE(put.back.empty(), "[pvp-stash-request] nothing comes back");
        CHECK_MESSAGE((match.Has(player) == list && match.Everything() == all), "[pvp-stash-request] nothing went");
    }
    const PW::ItemRequestResult put = match.PutAway(player, {{gun}, {thirty, 10}, {twenty, 20}});
    CHECK_MESSAGE((!put.refused && put.back == List{Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 10), Entry("nail_ammo", "pocket_2", 0, 20)}),
                  "[pvp-stash-request] each what was asked of it");
    CHECK_MESSAGE((match.Has(player) == List{Entry("nail_ammo", "pocket_1", 0, 20), list[3]}), "[pvp-stash-request] 20 of the 30 stay in their place");
}

TEST_CASE("world: outside: what another carries is not put away, nor what lies on the ground") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({});
    const K::EntityId other = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 30)}, {8.5F, 0.0F, 4.0F});
    CHECK_MESSAGE(match.PutAway(player, {{match.InSlot(other, kPocket1)}}).refused == ItemRefusal::OutOfReach, "[pvp-stash-request] another's");
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const K::EntityId lying = match.Lay(*PW::FindItem(rules, "nailer_v2"), {6.5F, 0.0F, 5.0F});
    CHECK_MESSAGE(match.PutAway(player, {{lying}}).refused == ItemRefusal::OutOfReach, "[pvp-stash-request] on the ground");
    CHECK(match.Has(other) == List{Entry("nail_ammo", "pocket_1", 0, 30)});
    CHECK(match.World().Get<PW::OnGround>(lying) != nullptr);
}

TEST_CASE("world: outside: an item taken out goes into the slot asked, onto a stack there, in the place of another, or where a pickup puts it") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({Entry("patchwood_ak", "primary", 21, 0), Entry("nail_ammo", "pocket_1", 0, 50), Entry("pack_basic", "backpack", 0, 0)});
    const K::EntityId pack = match.InSlot(player, kBackpack);
    // Where it says it was is not read: the slot asked is.
    PW::ItemRequestResult out = match.TakeOut(player, Entry("nailer_v2", "", 4, 0), player, kSecondary);
    CHECK_MESSAGE((!out.refused && out.back.empty()), "[pvp-stash-request] a free slot");
    const K::EntityId nailer = match.InSlot(player, kSecondary);
    REQUIRE(nailer != 0);
    CHECK_MESSAGE((match.World().Get<PW::Magazine>(nailer)->rounds == 4U && match.World().Get<PW::WeaponTiming>(nailer) != nullptr), "[pvp-stash-request] made whole");
    // Another weapon there leaves the World, with what it had.
    out = match.TakeOut(player, Entry("nailer_v2", "", 2, 0), player, kPrimary);
    CHECK_MESSAGE((!out.refused && out.back == List{Entry("patchwood_ak", "primary", 21, 0)}), "[pvp-stash-request] what was there comes back");
    // Onto the stack there: what fits.
    out = match.TakeOut(player, Entry("nail_ammo", "", 0, 30), player, kPocket1);
    CHECK_MESSAGE((!out.refused && out.left == 20U && out.back == List{Entry("nail_ammo", "", 0, 20)}), "[pvp-stash-partial] what does not fit comes back");
    CHECK_MESSAGE(match.CountOf(match.InSlot(player, kPocket1)) == 60U, "[pvp-stash-partial]");
    // On a full one there is no merging: the two change places.
    out = match.TakeOut(player, Entry("nail_ammo", "", 0, 5), player, kPocket1);
    CHECK_MESSAGE((!out.refused && out.back == List{Entry("nail_ammo", "pocket_1", 0, 60)} && match.CountOf(match.InSlot(player, kPocket1)) == 5U), "[pvp-stash-request] a full stack");
    // Into the pack by its name, and where a pickup puts it.
    REQUIRE(!match.TakeOut(player, Entry("rifle_ammo", "", 0, 8), pack).refused);
    CHECK_MESSAGE(match.CountOf(match.InSlot(pack, 1)) == 8U, "[pvp-stash-request] into a container");
    REQUIRE(!match.TakeOut(player, Entry("rifle_ammo", "", 0, 10)).refused);
    CHECK_MESSAGE(CountIn(match.Has(player), "rifle_ammo") == 18U, "[pvp-stash-request] where a pickup puts it");
    REQUIRE(!match.TakeOut(player, Entry("pack_basic", "", 0, 0, {Entry("nail_ammo", "pack_3", 0, 6)}), player, kPocket1 + 1).refused);
    CHECK_MESSAGE(match.CountOf(match.InSlot(match.InSlot(player, kPocket1 + 1), 3)) == 6U, "[pvp-stash-request] with what is in it, where it was in it");
    // Onto a stack of another kind, with room on it: the two change places.
    const std::uint32_t rifle = match.CountOf(match.InSlot(pack, 1));
    REQUIRE(rifle < 50U);
    out = match.TakeOut(player, Entry("nail_ammo", "", 0, 7), pack, 1);
    CHECK_MESSAGE((!out.refused && out.back == List{Entry("rifle_ammo", "pack_1", 0, rifle)} && match.CountOf(match.InSlot(pack, 1)) == 7U), "[pvp-stash-request] another kind of rounds");
}

TEST_CASE("world: outside: an item not taken out comes back as it was, and nothing on the body changed") {
    OutsideMatch match;
    const List list = {Entry("nailer_v2", "primary", 5, 0), Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_1", 0, 9)})};
    const K::EntityId player = match.Carrying(list);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const std::size_t all = match.Everything();
    struct Case final {
        PW::CarriedItem item;
        K::EntityId holder;
        std::uint32_t slot;
        ItemRefusal why;
    };
    const PW::CarriedItem nails = Entry("nail_ammo", "pocket_9", 0, 30);
    const std::vector<Case> cases = {
        {Entry("no_such_item", "", 0, 1), player, kPocket1, ItemRefusal::BadItem},
        {Entry("nail_ammo", "", 0, 61), player, kPocket1, ItemRefusal::BadItem},
        {Entry("pack_basic", "", 0, 0, {Entry("no_such_item", "pack_1", 0, 1)}), player, kPocket1, ItemRefusal::BadItem},
        {Entry("nailer_v2", "", 1, 0, {nails}), player, kPocket1, ItemRefusal::BadItem},
        {Entry("nailer_v2", "", 1, 5), player, kSecondary, ItemRefusal::BadItem},
        {nails, player, kPrimary, ItemRefusal::WrongKind},
        {nails, player, 99, ItemRefusal::NoSuchSlot},
        {nails, player, 0, ItemRefusal::NoSuchSlot},
        {nails, 987654321, 1, ItemRefusal::OutOfReach},
        {Entry("pack_basic", "", 0, 0), player, kBackpack, ItemRefusal::NotEmpty},
    };
    for (const Case& each : cases) {
        CAPTURE(each.item.item);
        CAPTURE(static_cast<int>(each.why));
        const PW::ItemRequestResult out = match.TakeOut(player, each.item, each.holder, each.slot);
        CHECK_MESSAGE(out.refused == each.why, "[pvp-stash-request] " << (out.refused ? static_cast<int>(*out.refused) : -1));
        CHECK_MESSAGE(out.back == List{each.item}, "[pvp-stash-request] it comes back");
        CHECK_MESSAGE((match.Has(player) == list && match.Everything() == all), "[pvp-stash-request] the body as it was");
    }
    CHECK(match.InSlot(player, kBackpack) == pack);
    // No room anywhere: where a pickup puts it is nowhere.
    REQUIRE(!match.TakeOut(player, Entry("patchwood_ak", "", 1, 0), player, kSecondary).refused);
    match.Fill(player);
    const PW::ItemRequestResult none = match.TakeOut(player, Entry("rifle_ammo", "", 0, 5));
    CHECK_MESSAGE((none.refused == ItemRefusal::SlotTaken && none.back == List{Entry("rifle_ammo", "", 0, 5)}), "[pvp-stash-request] no room");
    // Of a stack a part finds room, on the stack of 9: the rest comes back.
    const PW::ItemRequestResult some = match.TakeOut(player, Entry("nail_ammo", "", 0, 60));
    CHECK_MESSAGE((!some.refused && some.left == 9U && some.back == List{Entry("nail_ammo", "", 0, 9)}), "[pvp-stash-partial] " << some.left);
    CHECK_MESSAGE(match.CountOf(match.InSlot(pack, 1)) == 60U, "[pvp-stash-partial] what went in and what came back are what there was");
}

TEST_CASE("world: outside: a request that crosses the World's edge is carried out once: again, the same answer with the same items") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 50)});
    const K::EntityId gun = match.InSlot(player, kPrimary);
    const auto twice = [&](const PW::ItemAsked& ask) {
        const PW::ItemRequestResult first = match.Outside({ask}).front();
        const List after = match.Has(player);
        CHECK_FALSE(first.refused);
        CHECK_MESSAGE(match.Outside({ask}).front() == first, "[pvp-stash-once] the same answer");
        CHECK_MESSAGE(match.Has(player) == after, "[pvp-stash-once] not carried out again");
        return first;
    };
    CHECK(twice(match.Asked(player, 41, {.kind = PW::ItemOpKind::PutAway}, {{gun}}, {})).back.size() == 1U);
    CHECK(twice(match.Asked(player, 42, OutsideMatch::Out(player, kPocket1), {}, {Entry("nail_ammo", "", 0, 30)})).back == List{Entry("nail_ammo", "", 0, 20)});
    twice(match.Asked(player, 43, {.kind = PW::ItemOpKind::Give}, {}, {Entry("rifle_ammo", "", 0, 10)}));
    // Both in one step.
    const PW::ItemAsked ask = match.Asked(player, 44, {.kind = PW::ItemOpKind::Give}, {}, {Entry("rifle_ammo", "", 0, 10)});
    const std::vector<PW::ItemRequestResult> both = match.Outside({ask, ask});
    CHECK_MESSAGE((both[0] == both[1] && CountIn(match.Has(player), "rifle_ammo") == 20U), "[pvp-stash-once] both at once");
}

TEST_CASE("world: outside: where the rules let nothing be dropped an item is put away; where the players came with nothing only a merchant gives") {
    const auto ask = [](OutsideMatch& match, const K::EntityId player) {
        return std::vector{match.PutAway(player, {{match.InSlot(player, kPocket1)}}).refused, match.TakeOut(player, Entry("nail_ammo", "", 0, 5)).refused,
                           match.Give(player, {Entry("rifle_ammo", "", 0, 5)}).refused};
    };
    const List list = {Entry("nail_ammo", "pocket_1", 0, 50)};
    using Refused = std::vector<std::optional<ItemRefusal>>;
    {
        OutsideMatch match("field");
        const K::EntityId player = match.Carrying(list);
        match.World().ResourceMut<PW::GameRules>()->tables.playerActions.dropAndTakeItems = false;
        REQUIRE(match.Ask(player, Drop(match.InSlot(player, kPocket1))).refused == ItemRefusal::NotAllowedHere);
        CHECK_MESSAGE(ask(match, player) == Refused(3), "[pvp-stash-rules] no drop: all three all the same");
    }
    {
        OutsideMatch match("training");
        const K::EntityId player = match.Carrying(list);
        REQUIRE(match.World().Resource<PW::GameRules>()->tables.entry.carried == sim::CarriedEntry::None);
        CHECK_MESSAGE((ask(match, player) == Refused{ItemRefusal::NotAllowedHere, ItemRefusal::NotAllowedHere, std::nullopt}), "[pvp-stash-rules] came with nothing");
    }
    {
        OutsideMatch match("safehouse");
        const K::EntityId player = match.Carrying(list);
        CHECK_MESSAGE(ask(match, player) == Refused(3), "[pvp-stash-rules] the shipped safehouse: what is carried is the player's");
    }
}

TEST_CASE("world: outside: before the start, dead, or without a player nothing crosses the World's edge; what was to come in goes back, once and for all") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 50)});
    const PW::CarriedItem nailer = Entry("nailer_v2", "primary", 3, 0);
    const auto each = [&](const ItemRefusal why) {
        CAPTURE(static_cast<int>(why));
        CHECK_MESSAGE(match.PutAway(player, {{match.InSlot(player, kPocket1)}}).refused == why, "[pvp-stash-rules]");
        const PW::ItemRequestResult out = match.TakeOut(player, nailer);
        CHECK_MESSAGE((out.refused == why && out.back == List{nailer}), "[pvp-stash-rules] it goes back");
        const PW::ItemRequestResult give = match.Give(player, {nailer});
        CHECK_MESSAGE((give.refused == why && give.back.empty()), "[pvp-stash-rules] the merchant's stays the merchant's");
        CHECK(match.InSlot(player, kPrimary) == 0U);
    };
    const std::uint64_t started = match.World().Resource<PW::MatchInfo>()->startTick;
    match.World().ResourceMut<PW::MatchInfo>()->startTick = ~std::uint64_t{0};
    each(ItemRefusal::NotPlaying);
    match.World().ResourceMut<PW::MatchInfo>()->startTick = started;
    // Dead, with no respawn to come.
    match.World().GetMut<PW::PlayerCombat>(player)->respawnTick = ~std::uint64_t{0};
    match.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Dead;
    each(ItemRefusal::NotAlive);
    match.World().GetMut<PW::PlayerCombat>(player)->life = sim::LifeState::Alive;
    // A user without a player: told so, and never carried out after, the item being back where it was.
    PW::ItemAsked ask = match.Asked(player, 77, OutsideMatch::Out(player, kPrimary), {}, {nailer});
    const std::uint64_t user = std::exchange(ask.user, 4242);
    PW::ItemRequestResult none = match.Outside({ask}).front();
    CHECK_MESSAGE((none.refused == ItemRefusal::NoPlayer && none.back == List{nailer}), "[pvp-stash-rules] no player");
    match.World().GetMut<PW::Owner>(player)->userId = 4242;
    match.Run(1);
    CHECK_MESSAGE((match.Outside({ask}).front() == none && match.InSlot(player, kPrimary) == 0U), "[pvp-stash-rules] the answer it had");
    match.World().GetMut<PW::Owner>(player)->userId = user;
    // Of another leg: the same.
    ask = match.Asked(player, 78, OutsideMatch::Out(player, kPrimary), {}, {nailer});
    ask.otherLeg = true;
    none = match.Outside({ask}).front();
    CHECK_MESSAGE((none.refused == ItemRefusal::OtherLeg && none.back == List{nailer} && match.InSlot(player, kPrimary) == 0U), "[pvp-stash-next-leg]");
}

TEST_CASE("world: outside: what a merchant gives goes on whole or not at all, each where a pickup puts it after the ones before it") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({Entry("patchwood_ak", "primary", 21, 0), Entry("nail_ammo", "pocket_1", 0, 50)});
    // A pack, and what fits only into that pack's slots and the pockets left.
    REQUIRE(!match.Give(player, {Entry("pack_basic", "", 0, 0), Entry("nailer_v2", "", 12, 0), Entry("nail_ammo", "", 0, 20)}).refused);
    const K::EntityId pack = match.InSlot(player, kBackpack);
    REQUIRE_MESSAGE(pack != 0, "[pvp-give-whole] worn");
    REQUIRE_MESSAGE(match.InSlot(player, kSecondary) != 0, "[pvp-give-whole]");
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(match.InSlot(player, kSecondary))->rounds == 12U, "[pvp-give-whole]");
    CHECK_MESSAGE((match.CountOf(match.InSlot(player, kPocket1)) == 60U && CountIn(match.Has(player), "nail_ammo") == 70U), "[pvp-give-whole] the stack filled, the rest beside it");
    // Every place taken but one, and room for 5 on a stack.
    match.Fill(player);
    REQUIRE(!match.PutAway(player, {{match.InSlot(pack, 1)}}).refused);
    const List full = match.Has(player);
    const std::size_t all = match.Everything();
    const std::uint32_t room = 60U + (60U - match.CountOf(match.InSlot(player, kPocket1 + 1)));
    const auto refuses = [&](const List& offer, const ItemRefusal why) {
        const PW::ItemRequestResult give = match.Give(player, offer);
        CHECK_MESSAGE(give.refused == why, "[pvp-give-whole] " << (give.refused ? static_cast<int>(*give.refused) : -1));
        CHECK_MESSAGE((give.back.empty() && match.Has(player) == full && match.Everything() == all), "[pvp-give-whole] nothing of it");
    };
    refuses({Entry("nail_ammo", "", 0, 60), Entry("nail_ammo", "", 0, room - 60U + 1U)}, ItemRefusal::SlotTaken);
    refuses({Entry("rifle_ammo", "", 0, 1), Entry("nailer_v2", "", 0, 0)}, ItemRefusal::SlotTaken);
    refuses({Entry("rifle_ammo", "", 0, 1), Entry("no_such_item", "", 0, 1)}, ItemRefusal::BadItem);
    refuses({}, ItemRefusal::BadItem);
    CHECK_MESSAGE(!match.Give(player, {Entry("nail_ammo", "", 0, 60), Entry("nail_ammo", "", 0, room - 60U)}).refused, "[pvp-give-whole] to the last nail");
    CHECK(CountIn(match.Has(player), "nail_ammo") == CountIn(full, "nail_ammo") + room);
    // Each of the two would fit on the stack, not both.
    REQUIRE(!match.PutAway(player, {{match.InSlot(player, kPocket1), 10}}).refused);
    const List before = match.Has(player);
    CHECK_MESSAGE(match.Give(player, {Entry("nail_ammo", "", 0, 6), Entry("nail_ammo", "", 0, 6)}).refused == ItemRefusal::SlotTaken, "[pvp-give-whole] the first is there already");
    CHECK_MESSAGE(match.Has(player) == before, "[pvp-give-whole] nothing of it");
    CHECK_MESSAGE(!match.Give(player, {Entry("nail_ammo", "", 0, 6), Entry("nail_ammo", "", 0, 4)}).refused, "[pvp-give-whole] both on it");
    // As much as one by one, by a player who has what the Match itself made before: its ids are the lowest there are, which
    // what is only tried must not have.
    OutsideMatch fresh;
    const K::EntityId apart = fresh.Carrying({});
    const K::EntityId whole = fresh.Carrying({});
    for (const K::EntityId each : {apart, whole}) REQUIRE(!fresh.Give(each, {Entry("pack_basic", "", 0, 0)}).refused);
    fresh.Fill(apart);
    const std::uint32_t places = CountIn(fresh.Has(apart), "rifle_ammo") / 60;
    REQUIRE_MESSAGE(places > fresh.InSlot(whole, kBackpack), "the premise: more things than the pack's id is high");
    CHECK_MESSAGE(!fresh.Give(whole, List(places, Entry("rifle_ammo", "", 0, 60))).refused, "[pvp-give-whole] every place at once");
    CHECK_MESSAGE(fresh.Has(whole) == fresh.Has(apart), "[pvp-give-whole] every place at once");
}

TEST_CASE("world: outside: a trade takes its parts and gives what it brings, all of it or nothing; the places the parts leave are free; what was paid comes back to no one") {
    OutsideMatch match;
    AddBox(match.World());
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 50), Entry("box", "pocket_2", 0, 0, {Entry("nail_ammo", "b1", 0, 7)})});
    const K::EntityId gun = match.InSlot(player, kPrimary);
    const K::EntityId nails = match.InSlot(player, kPocket1);
    const K::EntityId boxed = match.InSlot(match.InSlot(player, kPocket1 + 1), 1);
    match.Fill(player);
    const K::EntityId other = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 50)});
    const List full = match.Has(player);
    const std::size_t all = match.Everything();
    const auto refuses = [&](const std::vector<PW::ItemPart>& parts, const List& items, const ItemRefusal why) {
        CAPTURE(static_cast<int>(why));
        const PW::ItemRequestResult trade = match.Trade(player, parts, items);
        CHECK_MESSAGE(trade.refused == why, "[pvp-trade-whole] " << (trade.refused ? static_cast<int>(*trade.refused) : -1));
        CHECK_MESSAGE((trade.back.empty() && match.Has(player) == full && match.Everything() == all), "[pvp-trade-whole] nothing changed");
    };
    const List rifle = {Entry("patchwood_ak", "", 30, 0)};
    const List cash = {Entry("cash", "", 0, 1)};  // in a pocket or the pack alone: the other weapon slot is free
    refuses({{nails, 50}, {987654321, 1}}, rifle, ItemRefusal::Gone);
    refuses({{nails, 50}, {match.InSlot(other, kPocket1), 1}}, rifle, ItemRefusal::OutOfReach);
    refuses({{nails, 51}}, rifle, ItemRefusal::BadCount);
    refuses({{nails, 10}, {nails, 10}}, rifle, ItemRefusal::Gone);
    refuses({{nails, 49}}, cash, ItemRefusal::SlotTaken);  // one left, and its place with it
    refuses({{boxed, 7}}, {Entry("rifle_ammo", "", 0, 60), Entry("rifle_ammo", "", 0, 60)}, ItemRefusal::SlotTaken);
    refuses({{nails, 50}}, {Entry("no_such_item", "", 0, 1)}, ItemRefusal::BadItem);
    refuses({{nails, 50}}, {}, ItemRefusal::BadItem);
    refuses({}, cash, ItemRefusal::SlotTaken);
    // Only the place the nails leave takes it.
    PW::ItemRequestResult trade = match.Trade(player, {{nails, 50}}, {Entry("rifle_ammo", "", 0, 33)});
    CHECK_MESSAGE((!trade.refused && trade.back.empty() && match.CountOf(match.InSlot(player, kPocket1)) == 33U), "[pvp-trade-whole] in the place they left");
    CHECK_MESSAGE((CountIn(match.Has(player), "nail_ammo") == 7U && match.Everything() == all), "[pvp-trade-whole] and they are gone");
    // Some of a stack, and a whole one, onto the stack that is left of it.
    const K::EntityId rounds = match.InSlot(player, kPocket1);
    trade = match.Trade(player, {{rounds, 13}, {boxed, 0}}, {Entry("rifle_ammo", "", 0, 40)});
    CHECK_MESSAGE((!trade.refused && trade.back.empty() && match.CountOf(rounds) == 60U && CountIn(match.Has(player), "nail_ammo") == 0U), "[pvp-trade-whole] some of a stack");
    // The gun in hand sold: the hand is empty of it, and what it is paid with goes where there is a place.
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.Run(1);
    trade = match.Trade(player, {{gun}}, {Entry("nail_ammo", "", 0, 30)});
    match.Run(static_cast<int>(sim::TicksFor(2.0, static_cast<std::uint64_t>(kStep))));
    CHECK_MESSAGE((!trade.refused && trade.back.empty() && match.InSlot(player, kPrimary) == 0U), "[pvp-trade-whole] the gun in hand");
    CHECK_MESSAGE((match.World().Get<PW::ActiveItem>(player)->slot == 0U && !match.World().Get<PW::ActiveItem>(player)->Changing()), "[pvp-trade-whole] the hand follows");
    CHECK_MESSAGE((CountIn(match.Has(player), "nailer_v2") == 0U && CountIn(match.Has(player), "nail_ammo") == 30U), "[pvp-trade-whole] paid");
}

TEST_CASE("world: outside: a trade asked again under its number is carried out once") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 50)});
    const PW::ItemAsked ask = match.Asked(player, 51, {.kind = PW::ItemOpKind::Give}, {{match.InSlot(player, kPocket1), 20}}, {Entry("rifle_ammo", "", 0, 10)});
    const std::vector<PW::ItemRequestResult> both = match.Outside({ask, ask});
    CHECK_MESSAGE((!both[0].refused && both[0] == both[1]), "[pvp-trade-once] at once");
    CHECK_MESSAGE(match.Outside({ask}).front() == both[0], "[pvp-trade-once] and later");
    CHECK_MESSAGE((CountIn(match.Has(player), "nail_ammo") == 30U && CountIn(match.Has(player), "rifle_ammo") == 10U), "[pvp-trade-once] taken once, given once");
}

TEST_CASE("world: outside: what a trade shows before it is asked is what the Match then does") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({});
    const List wares = {Entry("nail_ammo", "", 0, 60), Entry("nail_ammo", "", 0, 7),        Entry("rifle_ammo", "", 0, 25),
                        Entry("nailer_v2", "", 3, 0),  Entry("patchwood_ak", "", 30, 0),    Entry("pack_basic", "", 0, 0),
                        Entry("cash", "", 0, 300),     Entry("no_such_item", "", 0, 1)};
    std::mt19937 random(20270101);
    const auto upTo = [&](const std::size_t most) { return static_cast<std::size_t>(random() % (most + 1)); };
    const auto counts = [&](const List& list) {
        std::vector<std::uint32_t> each;
        for (const PW::CarriedItem& ware : wares) each.push_back(CountIn(list, ware.item));
        return each;
    };
    int done = 0;
    int refused = 0;
    for (int round = 0; round < 200; ++round) {
        CAPTURE(round);
        const PW::ItemTree own = PW::ItemTree::OfPlayer(*match.World().Resource<PW::GameRules>(), match.World(), match.World(), match.World(), player);
        std::vector<PW::ItemPart> parts;
        for (std::size_t left = own.Entries().empty() ? 0 : upTo(3); left != 0; --left) {
            const PW::HeldEntry& entry = own.Entries()[upTo(own.Entries().size() - 1)];
            // Now and then one more than there is.
            parts.push_back({entry.id, entry.count ? static_cast<std::uint32_t>(upTo(*entry.count + (upTo(9) == 0 ? 1U : 0U))) : 0U});
        }
        List brought;
        for (std::size_t left = 1 + upTo(2); left != 0; --left) brought.push_back(wares[upTo(wares.size() - (upTo(9) == 0 ? 1 : 2))]);
        const PW::TradeDecision shown = PW::PlanTrade(own, parts, brought);
        const List before = match.Has(player);
        const PW::ItemRequestResult result = match.Trade(player, parts, brought);
        if (std::holds_alternative<PW::TradePlan>(shown)) {
            ++done;
            CHECK_MESSAGE(!result.refused, "[pvp-trade-preview] shown as done: " << (result.refused ? static_cast<int>(*result.refused) : -1));
            std::vector<std::uint32_t> due = counts(before);
            const std::vector<std::uint32_t> more = counts(brought);
            for (std::size_t i = 0; i < wares.size(); ++i) {
                due[i] += more[i];
                for (const PW::ItemPart& part : parts) {
                    const PW::HeldEntry& entry = *own.Find(part.item);
                    if (own.DefinitionOf(entry.item)->id == wares[i].item) due[i] -= part.count != 0 ? part.count : entry.count.value_or(1);
                }
            }
            std::vector<std::pair<std::uint32_t, std::uint32_t>> places;
            for (const PW::HeldEntry* entry : std::get<PW::TradePlan>(shown).after.InPlaceOrder()) places.push_back({entry->slot, entry->count.value_or(0)});
            std::vector<std::pair<std::uint32_t, std::uint32_t>> there;
            const PW::ItemTree now = PW::ItemTree::OfPlayer(*match.World().Resource<PW::GameRules>(), match.World(), match.World(), match.World(), player);
            for (const PW::HeldEntry* entry : now.InPlaceOrder()) there.push_back({entry->slot, entry->count.value_or(0)});
            CHECK_MESSAGE(there == places, "[pvp-trade-preview] each where it was shown");
            CHECK_MESSAGE(counts(match.Has(player)) == due, "[pvp-trade-preview] what it took is gone, what it gave is there");
        } else {
            ++refused;
            REQUIRE_MESSAGE(std::holds_alternative<ItemRefusal>(shown), "every part is the player's own");
            CHECK_MESSAGE(result.refused == std::get<ItemRefusal>(shown), "[pvp-trade-preview] shown as refused");
            CHECK_MESSAGE(match.Has(player) == before, "[pvp-trade-preview] nothing changed");
        }
    }
    CHECK_MESSAGE((done >= 40 && refused >= 40), "the premise: both happen, " << done << " done, " << refused << " refused");
}

TEST_CASE("world: outside: the hand follows: the gun in hand put away, the default weapon; one put in a weapon slot is taken out as one picked up is") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 5, 0)});
    const auto hand = [&]() -> const PW::ActiveItem& { return *match.World().Get<PW::ActiveItem>(player); };
    const auto settle = [&] { match.Run(static_cast<int>(sim::TicksFor(2.0, static_cast<std::uint64_t>(kStep)))); };
    const K::EntityId gun = match.InSlot(player, kPrimary);
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.World().GetMut<PW::WeaponTiming>(gun)->reloadEndTick = TickOf(match.World()) + 30;
    match.Run(1);
    CHECK_MESSAGE(match.PutAway(player, {{gun}}).back == List{Entry("nailer_v2", "primary", 5, 0)}, "[pvp-stash-hand] as it was, not reloaded");
    settle();
    CHECK_MESSAGE((hand().slot == 0U && !hand().Changing() && match.InSlot(player, kPrimary) == 0U),
                  "[pvp-stash-hand] the default weapon: slot " << hand().slot << ", target " << hand().target << ", since " << hand().since << ", ready " << hand().readyTick);
    REQUIRE(!match.TakeOut(player, Entry("patchwood_ak", "", 7, 0), player, kSecondary).refused);
    settle();
    CHECK_MESSAGE((hand().slot == kSecondary && !hand().Changing()), "[pvp-stash-hand] taken out");
    // In the place of the one in hand: in hand, over its draw.
    const std::uint64_t asked = TickOf(match.World());
    CHECK(match.TakeOut(player, Entry("nailer_v2", "", 1, 0), player, kSecondary).back == List{Entry("patchwood_ak", "secondary", 7, 0)});
    CHECK_MESSAGE((hand().slot == kSecondary && hand().readyTick > asked), "[pvp-stash-hand] the other one drawn");
}

TEST_CASE("world: outside: two items taken out into one slot at once: the second changes places with the first, which comes back with the rounds it came with") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({});
    const std::vector<PW::ItemRequestResult> results =
        match.Outside({match.Asked(player, 1, OutsideMatch::Out(player, kPrimary), {}, {Entry("nailer_v2", "", 9, 0)}),
                       match.Asked(player, 2, OutsideMatch::Out(player, kPrimary), {}, {Entry("patchwood_ak", "", 17, 0)})});
    CHECK_MESSAGE((results[0].request == 1U && !results[0].refused && results[0].back.empty()), "[pvp-stash-hand]");
    CHECK_MESSAGE((results[1].request == 2U && !results[1].refused && results[1].back == List{Entry("nailer_v2", "primary", 9, 0)}), "[pvp-stash-hand] its 9 rounds");
    CHECK_MESSAGE(match.Has(player) == List{Entry("patchwood_ak", "primary", 17, 0)}, "[pvp-stash-hand]");
    // Those asked after a request that waits wait with it: each finds what the ones before it left.
    const std::vector<PW::ItemRequestResult> order =
        match.Outside({match.Asked(player, 3, OutsideMatch::Out(player, kPocket1), {}, {Entry("nail_ammo", "", 0, 10)}),
                       match.Asked(player, 4, OutsideMatch::Out(player, kPocket1), {}, {Entry("nail_ammo", "", 0, 20)}),
                       match.Asked(player, 5, Move(match.InSlot(player, kPrimary), player, kPocket1 + 1), {}, {})});
    CHECK_MESSAGE((order[0].request == 3U && order[1].request == 4U && order[2].request == 5U), "[pvp-stash-hand] answered in the order asked");
    CHECK_MESSAGE((match.Has(player) == List{Entry("nail_ammo", "pocket_1", 0, 30), Entry("patchwood_ak", "pocket_2", 17, 0)}), "[pvp-stash-hand]");
}

TEST_CASE("world: outside: in one step with the moves inside the World: each finds what the ones before it left") {
    OutsideMatch match;
    const K::EntityId player = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 50), Entry("pack_basic", "backpack", 0, 0, {Entry("rifle_ammo", "pack_1", 0, 9)})});
    const K::EntityId pack = match.InSlot(player, kBackpack);
    const std::size_t all = match.Everything();
    // The pack emptied, and put away: what was in it stays.
    std::vector<PW::ItemRequestResult> results =
        match.Outside({match.Asked(player, 1, Move(match.InSlot(pack, 1), player, kPocket1 + 1), {}, {}), match.Asked(player, 2, {.kind = PW::ItemOpKind::PutAway}, {{pack}}, {})});
    CHECK_MESSAGE((!results[0].refused && !results[1].refused && results[1].back == List{Entry("pack_basic", "backpack", 0, 0)}), "[pvp-stash-request] empty by then");
    CHECK_MESSAGE((match.Has(player) == List{Entry("nail_ammo", "pocket_1", 0, 50), Entry("rifle_ammo", "pocket_2", 0, 9)} && match.Everything() == all - 1), "[pvp-stash-request]");
    // A stack made by a split, changed at once for what is taken out into its slot.
    REQUIRE(!match.PutAway(player, {{match.InSlot(player, kPocket1 + 1)}}).refused);
    results = match.Outside({match.Asked(player, 3, Split(match.InSlot(player, kPocket1), player, kPocket1 + 1, 20), {}, {}),
                             match.Asked(player, 4, OutsideMatch::Out(player, kPocket1 + 1), {}, {Entry("nailer_v2", "", 4, 0)})});
    CHECK_MESSAGE((!results[0].refused && !results[1].refused && results[1].back == List{Entry("nail_ammo", "pocket_2", 0, 20)}), "[pvp-stash-request] the 20 split off");
    CHECK_MESSAGE((match.Has(player) == List{Entry("nail_ammo", "pocket_1", 0, 30), Entry("nailer_v2", "pocket_2", 4, 0)} && match.Everything() == all - 1), "[pvp-stash-request]");
}

TEST_CASE("world: outside: an item goes no deeper than the World holds: taken out beyond that it comes back whole") {
    OutsideMatch match;
    AddBox(match.World());
    // A box in a box, so many in all.
    const auto nested = [](const std::uint32_t boxes, const std::string& slot) {
        PW::CarriedItem item = Entry("box", boxes == 1 ? slot : "b1", 0, 0);
        for (std::uint32_t i = 1; i < boxes; ++i) item = Entry("box", i + 1 == boxes ? slot : "b1", 0, 0, {item});
        return item;
    };
    const K::EntityId player = match.Carrying({Entry("box", "pocket_1", 0, 0)});
    const K::EntityId box = match.InSlot(player, kPocket1);
    const PW::CarriedItem deepest = nested(PW::kMaxCarriedDepth, "pocket_2");
    const PW::ItemRequestResult out = match.TakeOut(player, deepest, box, 1);
    CHECK_MESSAGE((out.refused == ItemRefusal::TooDeep && out.back == List{deepest}), "[pvp-stash-request] too deep there");
    CHECK_FALSE(match.TakeOut(player, deepest, player, kPocket1 + 1).refused);
    CHECK_MESSAGE((match.Has(player) == List{Entry("box", "pocket_1", 0, 0), deepest}), "[pvp-stash-request] all of it where there is depth for it");
}
