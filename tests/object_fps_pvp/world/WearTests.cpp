// What the players wear of the save (world/WearItems.hpp; pvp-safehouse-body declaration 4), from outside: on the shipped
// safehouse stage a list a Client says makes what its player carries the same as the list, on every other stage it does
// nothing; and in the World nothing else moves an item or a round worn.
#include <doctest/doctest.h>

#include "CarriedTestSupport.hpp"
#include "GateSupport.hpp"
#include "ItemTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/WearItems.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

using List = std::vector<PW::CarriedItem>;

constexpr std::uint32_t kSecondary = kPrimary + 1;

List Pack(List contents) { return {Entry("pack_basic", "backpack", 0, 0, std::move(contents))}; }
List operator+(List list, const List& more) {
    list.insert(list.end(), more.begin(), more.end());
    return list;
}

// A lone Match on a shipped stage, the safehouse's players wearing a copy of the save's items; a test puts a list as TakeWornLists does.
struct WearMatch : PlayedMatch {
    K::EntityId player = 0;
    explicit WearMatch(const std::string& stage = "safehouse", const List& list = {}) : PlayedMatch(SafehouseEntering(sim::CarriedEntry::Worn), Survival(), 0, &WithItemDriver, Stage(stage)) {
        Run(3);
        player = AddPlayer({6.5F, 0.0F, 4.0F}, 0.0F, list);
        Run(1);
    }
    void Say(const List& list) {
        World().ResourceMut<PW::WornLists>()->byUser[World().Get<PW::Owner>(player)->userId] = list;
    }
    // The list said and worn, the hand settled.
    void Wear(const List& list) {
        Say(list);
        Settle();
    }
    void Settle() { Run(static_cast<int>(sim::TicksFor(2.0, static_cast<std::uint64_t>(kStep)))); }
    // Until the items are the list's: the step that wore it is the last one run.
    void WearOnly(const List& list) {
        Say(list);
        for (int i = 0; i < 20 && !World().Resource<PW::WornLists>()->byUser.empty(); ++i) Run(1);
        REQUIRE(World().Resource<PW::WornLists>()->byUser.empty());
    }
    List Carried() { return PW::CarriedOf(World(), player); }
    const PW::ActiveItem& Hand() { return *World().Get<PW::ActiveItem>(player); }
    K::EntityId At(const std::uint32_t slot) { return PW::ItemInSlot(World(), player, slot); }
    K::EntityId In(const K::EntityId holder, const std::uint32_t slot) { return PW::ItemInSlot(World(), holder, slot); }
};

// The items by slot, each level: a list's own order says nothing.
List Sorted(List list) {
    for (PW::CarriedItem& item : list) item.contents = Sorted(std::move(item.contents));
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.slot < b.slot; });
    return list;
}

} // namespace

TEST_CASE("world: wear: an empty-handed player says a list: it carries the list, the weapon slot's gun taken out; an empty list: nothing, the fists") {
    WearMatch match;
    REQUIRE(match.Carried().empty());
    const List list = List{Entry("nailer_v2", "primary", 7, 0), Entry("nail_ammo", "pocket_1", 0, 40)} + Pack({Entry("patchwood_ak", "pack_3", 30, 0)});
    match.Wear(list);
    CHECK_MESSAGE(Sorted(match.Carried()) == Sorted(list), "[pvp-wear-list] the player carries the list");
    CHECK_MESSAGE(match.Hand().slot == kPrimary, "[pvp-wear-hand] the gun in hand");
    CHECK_MESSAGE(!match.Hand().Changing(), "[pvp-wear-hand] taken out");
    match.Wear({});
    CHECK_MESSAGE(match.Carried().empty(), "[pvp-wear-list] an empty list: nothing carried");
    CHECK_MESSAGE(match.Hand().slot == 0U, "[pvp-wear-hand] the fists");
    CHECK_MESSAGE(OrphanItems(match.World()).empty(), "[pvp-wear-list] no item left in no holder");
}

TEST_CASE("world: wear: the way from the stash: into the backpack the hand stays; from there into a weapon slot the same gun is taken out; back again, the fists") {
    WearMatch match("safehouse");
    match.Wear(Pack({}));
    const K::EntityId pack = match.At(kBackpack);
    REQUIRE(pack != 0);
    match.Wear(Pack({Entry("nailer_v2", "pack_1", 12, 0)}));
    const K::EntityId gun = match.In(pack, 1);
    REQUIRE(gun != 0);
    CHECK_MESSAGE(match.At(kBackpack) == pack, "[pvp-wear-same] the backpack is the one it was");
    CHECK_MESSAGE(match.Hand() == PW::ActiveItem::Holding(0), "[pvp-wear-pack] a gun in the backpack is not in hand");
    match.WearOnly(Pack({}) + List{Entry("nailer_v2", "primary", 12, 0)});
    match.Run(2);
    CHECK_MESSAGE(match.At(kPrimary) == gun, "[pvp-wear-same] the same gun, now in the weapon slot");
    CHECK_MESSAGE(match.Hand().target == kPrimary, "[pvp-wear-hand] it is taken out");
    match.Settle();
    CHECK_MESSAGE((match.Hand().slot == kPrimary && match.Hand().Ready(TickOf(match.World()))), "[pvp-wear-hand] in hand");
    match.Wear(Pack({Entry("nailer_v2", "pack_2", 12, 0)}));
    CHECK_MESSAGE(match.In(pack, 2) == gun, "[pvp-wear-same] the same gun, in the backpack");
    CHECK_MESSAGE((match.Hand().slot == 0U && !match.Hand().Changing()), "[pvp-wear-hand] the fists");
}

TEST_CASE("world: wear: what the list does not change stays as it is: a box bought does not draw the gun again, a count changes on the same stack") {
    const List gun{Entry("nailer_v2", "primary", 12, 0), Entry("nail_ammo", "pocket_1", 0, 40)};
    WearMatch match;
    match.Wear(gun);
    const PW::ActiveItem hand = match.Hand();
    const K::EntityId nailer = match.At(kPrimary);
    const K::EntityId nails = match.At(kPocket1);
    match.Wear(List{gun[0], Entry("nail_ammo", "pocket_1", 0, 55), Entry("nail_ammo", "pocket_2", 0, 60)});
    CHECK_MESSAGE(match.At(kPrimary) == nailer, "[pvp-wear-same] the same gun");
    CHECK_MESSAGE(match.Hand() == hand, "[pvp-wear-still] the hand as it was: " << match.Hand().readyTick << " for " << hand.readyTick);
    CHECK_MESSAGE(match.At(kPocket1) == nails, "[pvp-wear-count] the same stack");
    REQUIRE_MESSAGE((nails != 0 && match.At(kPocket1 + 1) != 0), "[pvp-wear-count] both stacks are there");
    CHECK_MESSAGE(match.World().Get<PW::Stack>(nails)->count == 55U, "[pvp-wear-count] with its new count");
    CHECK_MESSAGE(match.World().Get<PW::Stack>(match.At(kPocket1 + 1))->count == 60U, "[pvp-wear-count] the box bought");
    // A second gun beside the one in hand: the hand stays.
    match.Wear(gun + List{Entry("patchwood_ak", "secondary", 30, 0)});
    CHECK_MESSAGE(match.Hand() == hand, "[pvp-wear-armed] another gun equipped: the hand as it was");
}

TEST_CASE("world: wear: two guns just alike, listed in another order with another item: each stays in its slot and the hand on its own") {
    WearMatch match;
    match.Wear({Entry("nailer_v2", "primary", 12, 0), Entry("nailer_v2", "secondary", 12, 0)});
    REQUIRE(match.Hand().slot == kPrimary);
    const PW::ActiveItem hand = match.Hand();
    const K::EntityId first = match.At(kPrimary);
    const K::EntityId second = match.At(kSecondary);
    match.Wear({Entry("nailer_v2", "secondary", 12, 0), Entry("nailer_v2", "primary", 12, 0), Entry("nail_ammo", "pocket_1", 0, 40)});
    CHECK_MESSAGE((match.At(kPrimary) == first && match.At(kSecondary) == second), "[pvp-wear-same] each gun in its slot");
    CHECK_MESSAGE(match.Hand() == hand, "[pvp-wear-still] the hand as it was");
}

TEST_CASE("world: wear: two weapons change places: the hand goes with its weapon, two of a kind told apart by their rounds") {
    std::string other = "patchwood_ak";
    SUBCASE("two kinds") {}
    SUBCASE("two of a kind") { other = "nailer_v2"; }
    CAPTURE(other);
    WearMatch match;
    match.Wear({Entry("nailer_v2", "primary", 12, 0), Entry(other, "secondary", 3, 0)});
    const K::EntityId inHand = match.At(kPrimary);
    const K::EntityId second = match.At(kSecondary);
    REQUIRE(match.Hand().slot == kPrimary);
    const std::uint64_t ready = match.Hand().readyTick;
    match.WearOnly({Entry(other, "primary", 3, 0), Entry("nailer_v2", "secondary", 12, 0)});
    match.Run(3);
    CHECK_MESSAGE((match.At(kSecondary) == inHand && match.At(kPrimary) == second), "[pvp-wear-swap] each the item it was");
    CHECK_MESSAGE(match.Hand() == (PW::ActiveItem{kSecondary, kSecondary, match.Hand().since, ready}), "[pvp-wear-swap] the hand with its weapon, not drawn again");
}

TEST_CASE("world: wear: a gun from the backpack put in the place of the one in hand is taken out over its draw; with both slots taken in one list, one is") {
    WearMatch match;
    match.Wear(List{Entry("nailer_v2", "primary", 12, 0)} + Pack({Entry("patchwood_ak", "pack_1", 30, 0)}));
    const K::EntityId ak = match.In(match.At(kBackpack), 1);
    REQUIRE(match.Hand().slot == kPrimary);
    const std::uint64_t before = TickOf(match.World());
    match.WearOnly(List{Entry("patchwood_ak", "primary", 30, 0)} + Pack({Entry("nailer_v2", "pack_1", 12, 0)}));
    match.Run(3);
    CHECK_MESSAGE(match.At(kPrimary) == ak, "[pvp-wear-replace] the AK in the slot in hand");
    CHECK_MESSAGE((match.Hand().slot == kPrimary && !match.Hand().Changing() && match.Hand().readyTick > before), "[pvp-wear-replace] over its draw: " << match.Hand().readyTick);
    // From nothing to two guns: the first slot's, once.
    match.Wear({});
    REQUIRE(match.Hand().slot == 0U);
    match.Wear({Entry("nailer_v2", "secondary", 12, 0), Entry("patchwood_ak", "primary", 30, 0)});
    CHECK_MESSAGE(match.Hand().slot == kPrimary, "[pvp-wear-first] the first weapon slot's, whatever the list's order");
}

TEST_CASE("world: wear: from any list to any other the player carries exactly the last one, no item left over") {
    // Seeded: each list puts a few of the shipped items in the places they go, a few in the backpack.
    for (std::uint32_t seed = 1; seed <= 8; ++seed) {
        CAPTURE(seed);
        std::mt19937 random(seed);
        const auto below = [&](const std::uint32_t n) { return static_cast<std::uint32_t>(random() % n); };
        const auto any = [&](const std::string& slot, const bool weaponOnly) {
            switch (below(weaponOnly ? 2 : 4)) {
            case 0: return Entry("nailer_v2", slot, below(3), 0);
            case 1: return Entry("patchwood_ak", slot, below(3), 0);
            case 2: return Entry("nail_ammo", slot, 0, 1 + below(3));
            default: return Entry("rifle_ammo", slot, 0, 1 + below(3));
            }
        };
        WearMatch match;
        for (int step = 0; step < 40; ++step) {
            CAPTURE(step);
            List list;
            for (const char* slot : {"primary", "secondary"}) {
                if (below(2) == 0) list.push_back(any(slot, true));
            }
            for (const char* slot : {"pocket_1", "pocket_2", "pocket_6"}) {
                if (below(2) == 0) list.push_back(any(slot, false));
            }
            if (below(3) != 0) {
                List inside;
                for (const char* slot : {"pack_1", "pack_2", "pack_18"}) {
                    if (below(2) == 0) inside.push_back(any(slot, false));
                }
                list = list + Pack(inside);
            }
            match.WearOnly(list);
            match.Run(2);
            CHECK_MESSAGE(Sorted(match.Carried()) == Sorted(list), "[pvp-wear-any]");
            CHECK_MESSAGE(PW::WornList(*match.World().Resource<PW::GameRules>(), 1, list) == match.Carried(), "[pvp-wear-told]");
            CHECK_MESSAGE(OrphanItems(match.World()).empty(), "[pvp-wear-any] an item in no holder");
        }
    }
}

TEST_CASE("world: wear: an entry the rules refuse is not worn, the others are") {
    WearMatch match;
    const List list = List{Entry("no_such_item", "pocket_1", 0, 1), Entry("nailer_v2", "primary", 12, 0), Entry("nail_ammo", "pocket_2", 0, 999)} +
                      Pack({Entry("no_such_item", "pack_1", 0, 1), Entry("nail_ammo", "pack_2", 0, 30)});
    match.Wear(list);
    CHECK_MESSAGE(Sorted(match.Carried()) == Sorted(List{Entry("nailer_v2", "primary", 12, 0)} + Pack({Entry("nail_ammo", "pack_2", 0, 30)})), "[pvp-wear-refused]");
    CHECK_MESSAGE(PW::WornList(*match.World().Resource<PW::GameRules>(), 1, list) == match.Carried(), "[pvp-wear-told] a list worn in part is not said again");
}

TEST_CASE("world: wear: on a stage that takes the save's items or reads none, a list said is dropped") {
    const List own{Entry("nailer_v2", "primary", 12, 0)};
    for (const char* stage : {"training", "field", "raid"}) {
        CAPTURE(stage);
        WearMatch match(stage, own);
        match.Wear({Entry("patchwood_ak", "primary", 30, 0), Entry("rifle_ammo", "pocket_1", 0, 30)});
        CHECK_MESSAGE(match.Carried() == own, "[pvp-wear-elsewhere] what it carries as it was");
        CHECK_MESSAGE(match.World().Resource<PW::WornLists>()->byUser.empty(), "[pvp-wear-elsewhere] dropped");
    }
}

// What the player does with what it has: fires, reloads, asks to drop and to move, dies and comes back.
TEST_CASE("world: wear: in the safehouse no shot, reload, request or respawn changes what is worn; on the field each does") {
    const List list{Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 40)};
    for (const bool worn : {true, false}) {
        CAPTURE(worn);
        WearMatch match(worn ? "safehouse" : "field", list);
        match.Settle();
        REQUIRE(match.Hand().slot == kPrimary);
        const std::uint32_t shots = match.Combat(match.player).shots;
        match.Tap(match.player, PW::kPressFire);
        CHECK_MESSAGE((match.Combat(match.player).shots == shots) == worn, "[pvp-wear-no-fire] a shot");
        CHECK_MESSAGE((match.Rounds(match.player) == 5U) == worn, "[pvp-wear-no-fire] a round");
        match.Tap(match.player, PW::kPressReload);
        match.Settle();
        CHECK_MESSAGE((match.Carried() == list) == worn, "[pvp-wear-no-reload] the rounds carried");
        const auto ask = [&](const PW::ItemOp& op) {
            const std::size_t before = match.World().Resource<ItemDriver>()->results.size();
            match.World().ResourceMut<PW::ItemInbox>()->Put(
                PW::ItemAsked{match.World().Get<PW::Owner>(match.player)->userId, 0, 500 + before, op});
            match.Run(10);
            const auto& results = match.World().Resource<ItemDriver>()->results;
            REQUIRE(results.size() == before + 1);
            return results.back().refused;
        };
        CHECK_MESSAGE((ask(Move(match.At(kPocket1), match.player, kPocket1 + 1)) == PW::ItemRefusal::WornFromSave) == worn, "[pvp-wear-no-request] a move");
        CHECK_MESSAGE((ask(Drop(match.At(kPrimary))) == PW::ItemRefusal::NotAllowedHere) == worn, "[pvp-wear-no-request] a drop");
        CHECK_MESSAGE((match.Carried() == list) == worn, "[pvp-wear-no-request] what it carries");
    }
    // The fists have no rounds: they punch there too.
    WearMatch fists;
    fists.Settle();
    fists.Tap(fists.player, PW::kPressFire);
    CHECK_MESSAGE(fists.Combat(fists.player).shots == 1U, "[pvp-wear-fists] a punch");
}

TEST_CASE("world: wear: in the safehouse nothing on the ground is picked up; a respawn leaves the rounds worn as the save has them, on the field it fills them") {
    const List list{Entry("nailer_v2", "primary", 5, 0)};
    for (const bool worn : {true, false}) {
        CAPTURE(worn);
        WearMatch match(worn ? "safehouse" : "field", list);
        match.Settle();
        const auto rifle = PW::FindItem(*match.World().Resource<PW::GameRules>(), "rifle_ammo");
        REQUIRE(rifle.has_value());
        const K::EntityId box = match.nextItem++;
        match.World().Insert(box, PW::Item{*rifle});
        match.World().Insert(box, PW::OnGround{match.Body(match.player).feet + Math::Vec3{0.0F, 0.0F, 1.0F}, 0.0F});
        match.World().Insert(box, PW::Stack{10});
        match.Run(3);
        const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
        const Math::Vec3 eye = match.Body(match.player).feet + Math::Vec3{0.0F, sim::EyeHeight(rules.characters.Player().bodySize, false), 0.0F};
        PW::PlayerInput press = LookFrom(eye, match.World().Get<PW::OnGround>(box)->position + Math::Vec3{0.0F, 0.5F * rules.items[*rifle].ground.size.y, 0.0F});
        press.Press(PW::kPressInteract, true);
        match.Steer(match.player, press);
        match.Run(6);
        CHECK_MESSAGE((match.World().Get<PW::OnGround>(box) != nullptr) == worn, "[pvp-wear-no-pickup] the box on the ground");
        // Out of the map: dead in either place, back after the death rules' seconds.
        const std::uint32_t lives = match.Combat(match.player).lives;
        match.World().GetMut<PW::PlayerBody>(match.player)->feet.y = -1000.0F;
        for (int i = 0; i < 1000 && match.Combat(match.player).lives == lives; ++i) match.Run(1);
        REQUIRE(match.Combat(match.player).lives == lives + 1);
        CHECK_MESSAGE((match.Rounds(match.player) == 5U) == worn, "[pvp-wear-respawn] rounds: " << match.Rounds(match.player));
        CHECK_MESSAGE(match.Hand().slot == kPrimary, "[pvp-wear-respawn] the gun in hand");
    }
}

// ---- What a stage's player_actions say (pvp-stage-item-rules declaration 6.3, J4 to J6, J9). On the field nothing is
// worn: there only the stage's own words can refuse.

TEST_CASE("world: player actions: a stage that lets nothing be dropped or taken: no drop, no pickup, no search; what is carried moves as ever, and the guns fire") {
    // Allowed too: what is asked here is what a stage that lets them does.
    for (const bool allowed : {false, true}) {
        CAPTURE(allowed);
        ItemMatch match(WithPlayerActions(ShippedContent(), "field", {allowed, true}), 0, Stage("field"));
        const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 40)});
        *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
        const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
        const Math::Vec3 before = match.Body(player).feet + Math::Vec3{0.0F, 0.0F, 1.0F};
        const K::EntityId box = match.Lay(*PW::FindItem(rules, "rifle_ammo"), before);
        match.World().Insert(box, PW::Stack{10});
        match.Run(3);
        match.Use(player, box);
        CHECK_MESSAGE((match.World().Get<PW::OnGround>(box) == nullptr) == allowed, "[pvp-act-no-pickup]");
        match.World().Despawn(box);
        const K::EntityId pack = match.Lay(*PW::FindItem(rules, "pack_basic"), before);
        match.Put(*PW::FindItem(rules, "nail_ammo"), pack, 1, 10);
        match.Run(3);
        match.Use(player, pack);
        CHECK_MESSAGE((match.World().Get<PW::Searching>(player)->holder == pack) == allowed, "[pvp-act-no-search]");
        match.PickUp(player, pack);
        CHECK_MESSAGE((match.World().Get<PW::OnGround>(pack) == nullptr) == allowed, "[pvp-act-no-pickup] held");
        const K::EntityId nails = match.InSlot(player, kPocket1);
        CHECK_MESSAGE(!match.Ask(player, Move(nails, player, kPocket1 + 3)).refused, "[pvp-act-no-drop] another slot of the player's");
        const auto dropped = match.Ask(player, Drop(nails)).refused;
        CHECK_MESSAGE(dropped == (allowed ? std::nullopt : std::optional(PW::ItemRefusal::NotAllowedHere)), "[pvp-act-no-drop]");
        CHECK_MESSAGE((match.World().Get<PW::OnGround>(nails) != nullptr) == allowed, "[pvp-act-no-drop] or still in the pocket");
        match.Tap(player, PW::kPressFire);
        CHECK_MESSAGE(match.Rounds(player) == 4U, "[pvp-act-no-drop] the other word is its own");
    }
}

TEST_CASE("world: player actions: a stage that lets no gun fire: no shot and no click, the fists punch, a reload as ever, and an item is dropped") {
    ItemMatch match(WithPlayerActions(ShippedContent(), "field", {true, false}), 0, Stage("field"));
    const K::EntityId player = match.Carrying({Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 40)});
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE((match.Combat(player).shots == 0U && match.Rounds(player) == 5U), "[pvp-act-no-fire]");
    match.World().GetMut<PW::Magazine>(match.InSlot(player, kPrimary))->rounds = 0;
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE(match.Combat(player).lastDryTick == 0U, "[pvp-act-no-fire] nor a click");
    match.Tap(player, PW::kPressReload);
    CHECK_MESSAGE(match.Timing(player).reloadEndTick != 0U, "[pvp-act-no-fire-reloads]");
    CHECK_MESSAGE(!match.Ask(player, Drop(match.InSlot(player, kPrimary))).refused, "[pvp-act-no-fire] the other word is its own");
    match.Run(130);
    match.Tap(player, PW::kPressFire);
    CHECK_MESSAGE(match.Combat(player).shots == 1U, "[pvp-act-no-fire-fists]");
}

TEST_CASE("world: hideout: an author's own safehouse, written as data only: its guns fire and spend nothing of the save's, nor are they reloaded or filled; nothing is dropped or moved") {
    ContentFolder folder;
    AddHideout(folder.root, kHideoutActions);
    std::string error;
    auto loaded = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(loaded.has_value(), error);
    const auto content = std::make_shared<const PW::GameContent>(std::move(*loaded));
    ItemMatch match(content, *content->FindArena("hideout"), *content->FindStage("hideout"));
    REQUIRE(match.World().Resource<PW::GameRules>()->tables.entry.Wears());
    const List list{Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 40)};
    const K::EntityId player = match.Carrying(list, {9.0F, 0.0F, 3.0F});
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    for (std::uint32_t shot = 1; shot <= 7; ++shot) {
        match.Tap(player, PW::kPressFire);
        match.Run(60);
        CHECK_MESSAGE(match.Combat(player).shots == shot, "[pvp-act-hideout-fire] more shots than rounds");
    }
    CHECK_MESSAGE(match.Rounds(player) == 5U, "[pvp-act-hideout-fire] no round spent");
    match.Tap(player, PW::kPressReload);
    CHECK_MESSAGE(match.Timing(player).reloadEndTick == 0U, "[pvp-act-hideout-reload]");
    const K::EntityId nails = match.InSlot(player, kPocket1);
    CHECK_MESSAGE(match.Ask(player, Drop(nails)).refused == PW::ItemRefusal::NotAllowedHere, "[pvp-act-hideout-items] a drop: the stage's word");
    CHECK_MESSAGE(match.Ask(player, Move(nails, player, kPocket1 + 1)).refused == PW::ItemRefusal::WornFromSave, "[pvp-act-hideout-items] a move: the save's");
    const std::uint32_t lives = match.Combat(player).lives;
    match.World().GetMut<PW::PlayerBody>(player)->feet.y = -1000.0F;
    for (int i = 0; i < 1000 && match.Combat(player).lives == lives; ++i) match.Run(1);
    REQUIRE(match.Combat(player).lives == lives + 1);
    CHECK_MESSAGE(PW::CarriedOf(match.World(), player) == list, "[pvp-act-hideout-items] the save's list, back from a death too");
}

// ---- Over the net.

namespace {

// The lists a test's Client says, each written once.
struct WearDriver final {
    static constexpr bool kInSummary = false;
    std::vector<List> say;
};
K::SystemResult DriveWear(K::ResMut<WearDriver> driver, K::MessageWriter<PW::WearCarried> writer) {
    if (driver.Read().say.empty()) return {};
    for (List& list : std::exchange(driver->say, {})) writer.Send(PW::WearCarried{std::move(list)});
    return {};
}
void AddWearDriver(O::WorldDescription& world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<WearDriver>({.name = "test.WearDriver"});
        setup.Registrar().AddSystem<&DriveWear>(PW::FrameSystem("test.DriveWear", std::string(O::DefaultSchedules::update)));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(WearDriver{});
            return {};
        });
    };
}

// Lists as the net hands a Match a Client's (the connection's Peer and its user), put by the test at the Match.
struct PeerLists final {
    static constexpr bool kInSummary = false;
    std::vector<N::FromPeer<PW::WearCarried>> waiting;
};
K::SystemResult WritePeerLists(K::ResMut<PeerLists> lists, K::MessageWriter<N::FromPeer<PW::WearCarried>> writer) {
    if (lists.Read().waiting.empty()) return {};
    for (N::FromPeer<PW::WearCarried>& list : std::exchange(lists->waiting, {})) writer.Send(std::move(list));
    return {};
}
O::WorldDescription WithPeerLists(O::WorldDescription world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<PeerLists>({.name = "test.PeerLists"});
        setup.Registrar().AddSystem<&WritePeerLists>(PW::FrameSystem("test.WritePeerLists", std::string(O::DefaultSchedules::preUpdate)));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(PeerLists{});
            return {};
        });
    };
    return world;
}

// A Match on a shipped stage and Clients on its endpoints, one frame each a step.
struct WearSession {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links;
    std::size_t stage = 0;
    std::unique_ptr<O::Product> match;
    std::vector<std::unique_ptr<O::Product>> clients;

    explicit WearSession(const int endpoints, const std::string& stageId = "safehouse") : stage(Stage(stageId)) {
        std::vector<N::MemoryLink> serverEnds;
        for (int i = 0; i < endpoints; ++i) {
            N::MemoryLinkSettings settings;
            settings.seed = static_cast<std::uint64_t>(90 + i);
            settings.aToB.fixedDelaySteps = 3;
            settings.bToA.fixedDelaySteps = 3;
            links.push_back(N::MemoryLink::Pair(settings));
            serverEnds.push_back(links.back().first);
        }
        match = BuildMatch(SafehouseEntering(sim::CarriedEntry::Worn), std::make_shared<HubLink>(serverEnds), std::make_shared<PW::Seats>(4), [c = clock] { return *c; }, 0, {}, 60, 0,
                           {}, {}, [this](PW::WorldOptions& options) { options.stage = stage; }, WithPeerLists);
        clients.resize(static_cast<std::size_t>(endpoints));
    }
    void Connect(const std::size_t endpoint, const std::uint64_t user) {
        clients[endpoint] = BuildClient(SafehouseEntering(sim::CarriedEntry::Worn), std::make_shared<N::MemoryLink>(links[endpoint].second), user, [c = clock] { return *c; }, 0, 0,
                                        AddWearDriver, stage);
    }
    K::World& Match() { return GameWorld(*match); }
    K::World& Client(const std::size_t endpoint) { return GameWorld(*clients[endpoint]); }
    void Say(const std::size_t endpoint, List list) { Client(endpoint).ResourceMut<WearDriver>()->say.push_back(std::move(list)); }
    void Frame() {
        REQUIRE(static_cast<bool>(match->RunFrame()));
        for (auto& client : clients) {
            if (client) REQUIRE(static_cast<bool>(client->RunFrame()));
        }
        for (auto& link : links) link.first.Advance();
        *clock += Ms(16);
    }
    void Frames(const int n) {
        for (int i = 0; i < n; ++i) Frame();
    }
};

} // namespace

TEST_CASE("world: wear: the codec reads back a tree, and one too deep does not read") {
    const PW::WearCarried said{List{Entry("nailer_v2", "primary", 12, 0)} + Pack({Entry("nail_ammo", "pack_2", 0, 30)})};
    PW::WearCarried back;
    CHECK_MESSAGE((RoundTrip(PW::WearCarriedCodec(), said, back) && back == said), "[pvp-wear-wire]");
    List deep;
    for (std::uint32_t i = 0; i <= PW::kMaxCarriedDepth; ++i) deep = {Entry("pack_basic", "backpack", 0, 0, deep)};
    CHECK_MESSAGE(!RoundTrip(PW::WearCarriedCodec(), PW::WearCarried{deep}, back), "[pvp-wear-wire] too deep");
}

TEST_CASE("world: wear: two Clients: each sees the other's gun in hand, not what is in the other's backpack nor its rounds") {
    WearSession session(2);
    session.Connect(0, 1);
    session.Connect(1, 2);
    session.Frames(90);
    const K::EntityId one = PlayerOf(session.Match(), 1);
    REQUIRE((one != 0 && PlayerOf(session.Match(), 2) != 0));
    session.Say(0, List{Entry("nailer_v2", "primary", 12, 0)} + Pack({Entry("nail_ammo", "pack_1", 0, 30)}));
    session.Frames(200);
    const K::EntityId gun = PW::ItemInSlot(session.Match(), one, kPrimary);
    const K::EntityId pack = PW::ItemInSlot(session.Match(), one, kBackpack);
    REQUIRE((gun != 0 && pack != 0));
    const K::EntityId nails = PW::ItemInSlot(session.Match(), pack, 1);
    REQUIRE(nails != 0);
    CHECK_MESSAGE(PW::CarriedOf(session.Client(0), one) == PW::CarriedOf(session.Match(), one), "[pvp-wear-own] its own Client sees all of it");
    K::World& other = session.Client(1);
    REQUIRE(other.Get<PW::ActiveItem>(one) != nullptr);
    CHECK_MESSAGE(other.Get<PW::ActiveItem>(one)->slot == kPrimary, "[pvp-wear-seen] the weapon slot in hand");
    CHECK_MESSAGE(PW::ItemInSlot(other, one, kPrimary) == gun, "[pvp-wear-seen] the gun");
    CHECK_MESSAGE(other.Get<PW::Item>(nails) == nullptr, "[pvp-wear-hidden] what is in the backpack");
    CHECK_MESSAGE(other.Get<PW::Magazine>(gun) == nullptr, "[pvp-wear-hidden] the rounds");
    CHECK_MESSAGE(PW::CarriedOf(session.Match(), PlayerOf(session.Match(), 2)).empty(), "[pvp-wear-own] the other carries nothing");
}

// The declaration's first check of step 2: the own Client predicts its hand, and the items come from the Match. Frame by
// frame, what it holds is the weapon before or the one after, in one change: never another, never back.
TEST_CASE("world: wear: the own Client sees one change of the weapon in hand a list, never one that comes and goes") {
    WearSession session(1);
    session.Connect(0, 1);
    session.Frames(90);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0);
    // The kinds of weapon in hand the own Client goes through (0: the fists; else the item's definition plus one).
    const auto through = [&](const List& list) {
        std::vector<std::uint32_t> kinds;
        session.Say(0, list);
        for (int i = 0; i < 240; ++i) {
            K::World& client = session.Client(0);
            const std::uint32_t slot = client.Get<PW::ActiveItem>(player)->slot;
            const K::EntityId item = slot != 0 ? PW::ItemInSlot(client, player, slot) : 0;
            const std::uint32_t kind = item != 0 ? client.Get<PW::Item>(item)->definition + 1 : 0;
            if (kinds.empty() || kinds.back() != kind) kinds.push_back(kind);
            session.Frame();
        }
        REQUIRE(Sorted(PW::CarriedOf(session.Client(0), player)) == Sorted(list));
        return kinds;
    };
    const PW::GameRules& rules = *session.Match().Resource<PW::GameRules>();
    const std::uint32_t nailer = *PW::FindItem(rules, "nailer_v2") + 1;
    const std::uint32_t ak = *PW::FindItem(rules, "patchwood_ak") + 1;
    using Kinds = std::vector<std::uint32_t>;
    CHECK_MESSAGE((through({Entry("nailer_v2", "primary", 12, 0)}) == Kinds{0, nailer}), "[pvp-wear-no-flash] a gun bought");
    CHECK_MESSAGE(through(List{Entry("nailer_v2", "primary", 12, 0)} + Pack({Entry("patchwood_ak", "pack_1", 30, 0)})) == Kinds{nailer},
                  "[pvp-wear-no-flash] another into the backpack");
    CHECK_MESSAGE(through(List{Entry("nailer_v2", "primary", 12, 0), Entry("patchwood_ak", "secondary", 30, 0)} + Pack({})) == Kinds{nailer},
                  "[pvp-wear-no-flash] equipped beside the one in hand");
    CHECK_MESSAGE(through(List{Entry("patchwood_ak", "primary", 30, 0), Entry("nailer_v2", "secondary", 12, 0)} + Pack({})) == Kinds{nailer},
                  "[pvp-wear-no-flash] the two change places");
    CHECK_MESSAGE((through(List{Entry("patchwood_ak", "secondary", 30, 0)} + Pack({Entry("nailer_v2", "pack_1", 12, 0)})) == Kinds{nailer, ak}),
                  "[pvp-wear-no-flash] another in its place");
    CHECK_MESSAGE((through(Pack({Entry("nailer_v2", "pack_1", 12, 0), Entry("patchwood_ak", "pack_2", 30, 0)})) == Kinds{ak, 0}),
                  "[pvp-wear-no-flash] put back into the backpack");
}

TEST_CASE("world: wear: a newer connection of the user wears its own list; one of a connection that no longer controls the player is not worn") {
    WearSession session(2);
    session.Connect(0, 1);
    session.Frames(90);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0);
    session.Say(0, {Entry("nailer_v2", "primary", 12, 0)});
    session.Frames(30);
    REQUIRE(PW::CarriedOf(session.Match(), player).size() == 1);
    const K::EntityId older = session.Match().Resource<PW::SeatedPlayers>()->byPeer.begin()->first;
    session.Connect(1, 1);
    // The older one says a list every frame until the newer one has the player.
    bool taken = false;
    for (int i = 0; i < 200 && !taken; ++i) {
        session.Say(0, {Entry("nailer_v2", "primary", 1, 0)});
        session.Frame();
        const auto& byPeer = session.Match().Resource<PW::SeatedPlayers>()->byPeer;
        taken = byPeer.size() == 1 && session.Client(1).Resource<N::NetWorldLink>()->clientPeer != 0;
    }
    REQUIRE(taken);
    session.Frames(60);
    REQUIRE(PlayerOf(session.Match(), 1) == player);
    session.Say(1, {Entry("patchwood_ak", "primary", 30, 0)});
    session.Frames(60);
    CHECK_MESSAGE(PW::CarriedOf(session.Match(), player) == List{Entry("patchwood_ak", "primary", 30, 0)}, "[pvp-wear-reconnect]");
    // A list of the older connection read only now, of the same user; then the same one from the connection that controls.
    const auto& byPeer = session.Match().Resource<PW::SeatedPlayers>()->byPeer;
    REQUIRE(byPeer.size() == 1);
    const K::EntityId newer = byPeer.begin()->first;
    REQUIRE(newer != older);
    const List late{Entry("nailer_v2", "primary", 2, 0)};
    const auto from = [&](const K::EntityId sender) {
        session.Match().ResourceMut<PeerLists>()->waiting.push_back(N::FromPeer<PW::WearCarried>{sender, 1, PW::WearCarried{late}});
        session.Frames(5);
        return PW::CarriedOf(session.Match(), player) == late;
    };
    CHECK_MESSAGE(!from(older), "[pvp-wear-reconnect] a list of a connection taken over");
    CHECK_MESSAGE(from(newer), "[pvp-wear-reconnect] the controlling one's");
}
