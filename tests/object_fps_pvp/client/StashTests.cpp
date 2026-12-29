// The stash page's moves (client/Stash.hpp; safehouse phase 1 declaration section 4): a carried item put away goes whole
// to the end of the stash; a stashed one taken out goes into the carried list by the pickup's rule, what fits of it, the
// rest of a stack staying; what moves nothing says why and leaves the save as it was. The rest of the save never changes.
#include <doctest/doctest.h>

#include "SaveFolder.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/client/CarriedPlacer.hpp"
#include "object_fps_pvp/client/Merchants.hpp"
#include "object_fps_pvp/client/Stash.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;
namespace PC = object_fps_pvp::client;
namespace sim = object_fps_pvp::sim;

namespace {

// The rules a World plays the shipped content with (only the items and the character's slots matter here): primary
// and secondary take a weapon each (the Nailer's magazine holds 12), pocket_1 to pocket_6 the boxes (60 to a stack) and either weapon.
PW::GameRules ShippedRules() { return PW::GameRulesOf(*ShippedContent(), PW::RuleTables{}, 0); }

PW::CarriedItem Carried(const std::string& item, const std::string& slot, const std::uint32_t rounds = 0, const std::uint32_t count = 0) {
    return PW::CarriedItem{item, slot, rounds, count};
}

// A save with a record and an entry whose receipt is written (neither is a move's to change), carrying and stashing what it is given.
PC::PlayerSave SaveOf(std::vector<PW::CarriedItem> carried, std::vector<PC::StashedItem> stash) {
    PC::PlayerSave save;
    save.body.items = std::move(carried);
    save.stash = std::move(stash);
    save.record = {3, 2};
    save.body.match = PC::SaveEntry{10, 11, 12, PC::EntryAddress{"127.0.0.1:1"}, std::nullopt, true};
    return save;
}

// The six pockets full of boxes.
std::vector<PW::CarriedItem> FullPockets() {
    return {Carried("nail_ammo", "pocket_1", 0, 60), Carried("nail_ammo", "pocket_2", 0, 60), Carried("nail_ammo", "pocket_3", 0, 60),
            Carried("nail_ammo", "pocket_4", 0, 60), Carried("nail_ammo", "pocket_5", 0, 60), Carried("nail_ammo", "pocket_6", 0, 60)};
}

// Refused: the save as it was, no slot; the item the move is about (none given: the stash's first, as a take-out's).
void CheckRefused(const PC::StashMove& move, const PC::PlayerSave& save, const PC::StashRefusalCode code, const char* text,
                  const std::optional<PC::StashedItem>& about = std::nullopt) {
    const std::string what(text); // doctest writes a const char* in a _MESSAGE as a number
    REQUIRE_MESSAGE(move.refused.has_value(), "[st-take-refused] " << what);
    CHECK_MESSAGE(move.refused->code == code, "[st-take-refused] " << what << ": " << PC::ToString(move.refused->code));
    CHECK_MESSAGE(move.save == save, "[st-take-refused] " << what << ": the save as it was");
    CHECK_MESSAGE(move.slots.empty(), "[st-take-refused] " << what);
    const PC::StashedItem item = about.value_or(save.stash.empty() ? PC::StashedItem{} : save.stash[0]);
    CHECK_MESSAGE(move.item == item, "[st-take-refused] " << what << ": the item as the save has it, " << move.item.item);
}

} // namespace

TEST_CASE("client: stash: an item's place after a move: where it went, with what holds it, or where what it changed places with was; not in the list any more, none") {
    const PW::GameRules rules = ShippedRules();
    PW::CarriedItem worn = Carried("pack_basic", "backpack");
    PW::CarriedItem inner = Carried("pack_basic", "pack_4");  // of a save of before
    inner.contents = {Carried("nail_ammo", "pack_2", 0, 20)};
    worn.contents = {inner};
    const std::vector<PW::CarriedItem> before{Carried("nail_ammo", "pocket_1", 0, 40), worn, Carried("pack_basic", "pocket_3")};
    const PC::CarriedPlacer was(rules, before);
    const auto at = [&](const PC::CarriedPlacer& in, const std::vector<std::size_t>& path) {
        for (GYO::Kernel::EntityId id = 1; id <= in.Tree().Entries().size(); ++id) {
            if (std::ranges::equal(in.PathOf(id), path)) return id;
        }
        return GYO::Kernel::EntityId{0};
    };
    const auto place = [&](const std::vector<std::size_t>& path) { return PC::SlotPathOf(was.Tree(), at(was, path)); };
    CHECK_MESSAGE((place({1, 0, 0}) == PC::SlotPath{7, 4, 2} && PC::SlotPathOf(was.Tree(), PC::CarriedPlacer::kRoot).empty()), "[pvp-window-follows] the slots down to it");
    // The nails before them gone from the list: another number, the same place.
    const PC::CarriedPlacer fewer(rules, std::vector<PW::CarriedItem>{worn, before[2]});
    CHECK_MESSAGE(PC::Followed(was.Tree(), fewer.Tree(), at(was, {1, 0}), place({0}), std::nullopt) == at(fewer, {0, 0}), "[pvp-window-follows] another moved");
    // The worn one and the pocket's changed places: each where the other was, what is in it with it.
    PW::CarriedItem off = worn;
    off.slot = "pocket_3";
    const PC::CarriedPlacer changed(rules, std::vector<PW::CarriedItem>{Carried("pack_basic", "backpack"), before[0], off});
    const auto followed = [&](const std::vector<std::size_t>& path) { return PC::Followed(was.Tree(), changed.Tree(), at(was, path), place({1}), place({2})); };
    CHECK_MESSAGE((followed({1}) == at(changed, {2}) && followed({2}) == at(changed, {0}) && followed({1, 0}) == at(changed, {2, 0}) && followed({1, 0, 0}) == at(changed, {2, 0, 0})),
                  "[pvp-window-follows] changed places");
    CHECK_MESSAGE(followed({0}) == at(changed, {1}), "[pvp-window-follows] one that is in neither");
    // Out of the list, or another kind of item where it should be: none.
    CHECK_MESSAGE(PC::Followed(was.Tree(), fewer.Tree(), at(was, {0}), place({0}), std::nullopt) == 0, "[pvp-window-follows] put away");
    CHECK_MESSAGE(PC::Followed(was.Tree(), fewer.Tree(), at(was, {2}), std::nullopt, place({2})) == 0, "[pvp-window-follows] changed for the stash's");
    const PC::CarriedPlacer behind(rules, std::vector<PW::CarriedItem>{Carried("nail_ammo", "pocket_3", 0, 5)});
    CHECK_MESSAGE(PC::Followed(was.Tree(), behind.Tree(), at(was, {2}), std::nullopt, std::nullopt) == 0, "[pvp-window-follows] another item there by now");
}

TEST_CASE("client: stash: putting away moves the carried item whole, its state with it, to the end of the stash") {
    const PW::GameRules rules = ShippedRules();
    const PC::PlayerSave save = SaveOf({Carried("nailer_v2", "primary", 7), Carried("nail_ammo", "pocket_1", 0, 40)}, {{"nail_ammo", 0, 5}});
    const PC::StashMove weapon = PC::PutAway(rules, save, 0);
    REQUIRE_MESSAGE(!weapon.refused, "[st-put]");
    PC::PlayerSave expected = SaveOf({Carried("nail_ammo", "pocket_1", 0, 40)}, {{"nail_ammo", 0, 5}, {"nailer_v2", 7, 0}});
    CHECK_MESSAGE(weapon.save == expected, "[st-put] the Nailer and its 7 rounds to the stash's end; the record and the entry as they were");
    CHECK_MESSAGE((weapon.item == PC::StashedItem{"nailer_v2", 7, 0}), "[st-put] what moved");
    // A box joins no stack of the stash: the stash has none.
    const PC::StashMove box = PC::PutAway(rules, weapon.save, 0);
    REQUIRE_MESSAGE(!box.refused, "[st-put]");
    expected = SaveOf({}, {{"nail_ammo", 0, 5}, {"nailer_v2", 7, 0}, {"nail_ammo", 0, 40}});
    CHECK_MESSAGE(box.save == expected, "[st-put] the box after the others, its count with it");
    CHECK_MESSAGE((box.item == PC::StashedItem{"nail_ammo", 0, 40}), "[st-put] what moved");
    // An item the game does not know is put away as any (no rule is asked).
    const PC::StashMove unknown = PC::PutAway(rules, SaveOf({Carried("mystery", "pocket_9", 2, 3)}, {}), 0);
    REQUIRE_MESSAGE(!unknown.refused, "[st-put] an unknown item");
    CHECK_MESSAGE(unknown.save == SaveOf({}, {{"mystery", 2, 3}}), "[st-put] an unknown item");
    // No item at that place: nothing moves.
    const PC::StashMove none = PC::PutAway(rules, save, 2);
    REQUIRE_MESSAGE(none.refused.has_value(), "[st-put] no item there");
    CHECK_MESSAGE(none.refused->code == PC::StashRefusalCode::NoEntry, "[st-put]");
    CHECK_MESSAGE(none.save == save, "[st-put] no item there: the save as it was");
    CHECK_MESSAGE(none.item == PC::StashedItem{}, "[st-put] no item there: none");
}

TEST_CASE("client: stash: taking out places the item by the pickup's rule; taken whole, it leaves the stash") {
    const PW::GameRules rules = ShippedRules();
    // A weapon to its slot.
    const PC::StashMove weapon = PC::TakeOut(rules, SaveOf({}, {{"nail_ammo", 0, 5}, {"nailer_v2", 7, 0}}), 1);
    REQUIRE_MESSAGE(!weapon.refused, "[st-take]");
    CHECK_MESSAGE(weapon.save == SaveOf({Carried("nailer_v2", "primary", 7)}, {{"nail_ammo", 0, 5}}), "[st-take] the Nailer in primary, out of the stash");
    CHECK_MESSAGE(weapon.slots == std::vector<std::string>{"primary"}, "[st-take]");
    CHECK_MESSAGE(weapon.left == 0, "[st-take]");
    CHECK_MESSAGE((weapon.item == PC::StashedItem{"nailer_v2", 7, 0}), "[st-take] what moved");
    // A box fills the carried stack first, the rest to the next free pocket.
    const PC::StashMove box = PC::TakeOut(rules, SaveOf({Carried("nail_ammo", "pocket_1", 0, 40)}, {{"nail_ammo", 0, 30}}), 0);
    REQUIRE_MESSAGE(!box.refused, "[st-take-merge]");
    CHECK_MESSAGE(box.save == SaveOf({Carried("nail_ammo", "pocket_1", 0, 60), Carried("nail_ammo", "pocket_2", 0, 10)}, {}),
                  "[st-take-merge] 20 to pocket_1's stack, 10 to pocket_2");
    CHECK_MESSAGE((box.slots == std::vector<std::string>{"pocket_1", "pocket_2"}), "[st-take-merge]");
    CHECK_MESSAGE((box.item == PC::StashedItem{"nail_ammo", 0, 30}), "[st-take-merge] what moved");
}

TEST_CASE("client: stash: a stack partly taken out: what fits goes, the rest stays in the stash") {
    std::vector<PW::CarriedItem> carried = FullPockets();
    carried[0].count = 40;
    const PC::StashMove move = PC::TakeOut(ShippedRules(), SaveOf(carried, {{"nailer_v2", 3, 0}, {"nail_ammo", 0, 50}}), 1);
    REQUIRE_MESSAGE(!move.refused, "[st-take-partial]");
    carried[0].count = 60;
    CHECK_MESSAGE(move.save == SaveOf(carried, {{"nailer_v2", 3, 0}, {"nail_ammo", 0, 30}}), "[st-take-partial] 20 to pocket_1, 30 stay in the stash");
    CHECK_MESSAGE(move.slots == std::vector<std::string>{"pocket_1"}, "[st-take-partial]");
    CHECK_MESSAGE(move.left == 30, "[st-take-partial]");
    CHECK_MESSAGE((move.item == PC::StashedItem{"nail_ammo", 0, 20}), "[st-take-partial] what moved: the part that went");
}

TEST_CASE("client: stash: what does not fit, an item the game does not know or a state not its item's is not taken out") {
    const PW::GameRules rules = ShippedRules();
    std::vector<PW::CarriedItem> armed = FullPockets();
    armed.push_back(Carried("nailer_v2", "primary", 3));
    armed.push_back(Carried("patchwood_ak", "secondary", 3));
    const PC::PlayerSave slotTaken = SaveOf(armed, {{"nailer_v2", 12, 0}});
    CheckRefused(PC::TakeOut(rules, slotTaken, 0), slotTaken, PC::StashRefusalCode::NoSlot, "the weapon slots and the pockets taken");
    const PC::PlayerSave pocketsFull = SaveOf(FullPockets(), {{"nail_ammo", 0, 10}});
    CheckRefused(PC::TakeOut(rules, pocketsFull, 0), pocketsFull, PC::StashRefusalCode::NoRoom, "the pockets full");
    const PC::PlayerSave unknown = SaveOf({}, {{"mystery", 0, 1}});
    CheckRefused(PC::TakeOut(rules, unknown, 0), unknown, PC::StashRefusalCode::UnknownItem, "an unknown item");
    const PC::PlayerSave overStack = SaveOf({}, {{"nail_ammo", 0, 90}});
    CheckRefused(PC::TakeOut(rules, overStack, 0), overStack, PC::StashRefusalCode::BadState, "more than a stack");
    const PC::PlayerSave countedWeapon = SaveOf({}, {{"nailer_v2", 12, 4}});
    CheckRefused(PC::TakeOut(rules, countedWeapon, 0), countedWeapon, PC::StashRefusalCode::BadState, "a weapon with a count");
    const PC::PlayerSave holdingBox = SaveOf({}, {{"nail_ammo", 0, 10, {Carried("nail_ammo", "pack_1", 0, 5)}}});
    CheckRefused(PC::TakeOut(rules, holdingBox, 0), holdingBox, PC::StashRefusalCode::BadState, "a box holding items");
    const PC::PlayerSave empty = SaveOf({}, {});
    CheckRefused(PC::TakeOut(rules, empty, 0), empty, PC::StashRefusalCode::NoEntry, "no item there");
}

TEST_CASE("client: stash: a container moves with what is inside it, both ways; a carried container keeps it when another item is taken out") {
    const PW::GameRules rules = ShippedRules();
    PW::CarriedItem pack = Carried("pack_basic", "backpack");
    pack.contents = {Carried("nail_ammo", "pack_1", 0, 30), Carried("patchwood_ak", "pack_2", 30)};
    const PC::StashedItem stashedPack{"pack_basic", 0, 0, pack.contents};

    // A pouch (the test's own: not worn, so it holds items anywhere) out of the pack, what is inside it with it.
    PW::GameRules pouched = rules;
    sim::ItemDefinition pouch = rules.items[*PW::FindItem(rules, "pack_basic")];
    pouch.id = "pouch";
    pouch.slots = {"pack"};
    pouched.items.push_back(pouch);
    PW::CarriedItem holding = Carried("pack_basic", "backpack");
    holding.contents = {PW::CarriedItem{"pouch", "pack_1", 0, 0, pack.contents}};
    const std::vector<std::size_t> inPack{0, 0};
    const PC::StashMove put = PC::PutAway(pouched, SaveOf({holding}, {}), inPack);
    REQUIRE_MESSAGE(!put.refused, "[st-contents]");
    CHECK_MESSAGE(put.save == SaveOf({Carried("pack_basic", "backpack")}, {{"pouch", 0, 0, pack.contents}}), "[st-contents] put away: the pouch and what is inside it to the stash");
    CHECK_MESSAGE((put.item == PC::StashedItem{"pouch", 0, 0, pack.contents}), "[st-contents] what moved");

    const PC::StashMove taken = PC::TakeOut(rules, SaveOf({}, {stashedPack}), 0);
    REQUIRE_MESSAGE(!taken.refused, "[st-contents] " << (taken.refused ? taken.refused->detail : ""));
    CHECK_MESSAGE(taken.save == SaveOf({pack}, {}), "[st-contents] taken out: the backpack in its slot, what is inside it with it");
    CHECK_MESSAGE(taken.slots == std::vector<std::string>{"backpack"}, "[st-contents]");
    CHECK_MESSAGE(taken.item == stashedPack, "[st-contents] what moved");

    const PC::StashMove box = PC::TakeOut(rules, SaveOf({pack}, {{"nail_ammo", 0, 10}}), 0);
    REQUIRE_MESSAGE(!box.refused, "[st-contents]");
    REQUIRE(box.save.body.items.size() == 2U);
    CHECK_MESSAGE(box.save.body.items[0] == pack, "[st-contents] the carried backpack and what is inside it as they were");
}

TEST_CASE("client: stash: the pockets full, taking out goes into the worn backpack; a container whose tree would go too deep fits nowhere") {
    PW::GameRules rules = ShippedRules();
    const PW::CarriedItem pack = Carried("pack_basic", "backpack");
    std::vector<PW::CarriedItem> carried = FullPockets();
    carried.push_back(pack);
    const PC::StashMove box = PC::TakeOut(rules, SaveOf(carried, {{"nail_ammo", 0, 25}}), 0);
    REQUIRE_MESSAGE(!box.refused, "[i4m-stash-pack]");
    std::vector<PW::CarriedItem> expected = carried;
    expected.back().contents = {Carried("nail_ammo", "pack_1", 0, 25)};
    CHECK_MESSAGE(box.save == SaveOf(expected, {}), "[i4m-stash-pack] into the pack's first slot");
    CHECK_MESSAGE(box.slots == std::vector<std::string>{"pack_1"}, "[i4m-stash-pack] the slot by the pack's name");
    // A pouch (the test's own container, goes in a pack slot, holds one) eight deep cannot go in the pack (depth 2 + 8 > 8).
    sim::ItemDefinition pouch = rules.items[*PW::FindItem(rules, "pack_basic")];
    pouch.id = "pouch";
    pouch.slots = {"pack"};
    pouch.container = {sim::EquipmentSlot{"p1", "pack"}};
    rules.items.push_back(pouch);
    PW::CarriedItem deep = Carried("pouch", "p1");
    for (int level = 0; level < 7; ++level) {
        PW::CarriedItem outer = Carried("pouch", "p1");
        outer.contents = {deep};
        deep = outer;
    }
    const PC::PlayerSave tooDeep = SaveOf(carried, {{"pouch", 0, 0, deep.contents}});
    CheckRefused(PC::TakeOut(rules, tooDeep, 0), tooDeep, PC::StashRefusalCode::NoSlot, "a tree that would go nine deep");
    // One five deep fits (2 + 5), and goes in whole.
    PW::CarriedItem middle = Carried("pouch", "p1");
    for (int level = 0; level < 3; ++level) {
        PW::CarriedItem around = Carried("pouch", "p1");
        around.contents = {middle};
        middle = around;
    }
    const PC::StashMove nested = PC::TakeOut(rules, SaveOf(carried, {{"pouch", 0, 0, {middle}}}), 0);
    PW::CarriedItem outer = Carried("pouch", "pack_1");
    outer.contents = {middle};
    expected.back().contents = {outer};
    CHECK_MESSAGE(nested.save == SaveOf(expected, {}), "[st-contents] a tree that fits, with all of it");
}

TEST_CASE("client: stash: taken out into a chosen slot, the item goes there whole; a slot of another kind, a taken one or too deep is refused") {
    PW::GameRules rules = ShippedRules();
    const PW::CarriedItem pack = Carried("pack_basic", "backpack");
    // Into the character's pocket_3, not the first free one: whole, the stack too, and it leaves the stash.
    const PC::PlayerSave pocket = SaveOf({pack}, {{"nail_ammo", 0, 25}, {"nailer_v2", 7, 0}});
    const std::vector<std::size_t> character;
    const PC::StashMove box = PC::TakeOutTo(rules, pocket, 0, character, "pocket_3");
    REQUIRE_MESSAGE(!box.refused, "[i4u-stash-slot] " << PC::ToString(box.refused->code));
    CHECK_MESSAGE(box.save == SaveOf({pack, Carried("nail_ammo", "pocket_3", 0, 25)}, {{"nailer_v2", 7, 0}}), "[i4u-stash-slot] the chosen pocket");
    CHECK_MESSAGE(box.slots == std::vector<std::string>{"pocket_3"}, "[i4u-stash-slot]");
    CHECK_MESSAGE((box.item == PC::StashedItem{"nail_ammo", 0, 25}), "[i4u-stash-slot] what moved");
    // Into a slot of the worn backpack (the holder by its place in the carried list).
    const std::vector<std::size_t> inPack{0};
    const PC::StashMove packed = PC::TakeOutTo(rules, pocket, 0, inPack, "pack_2");
    REQUIRE_MESSAGE(!packed.refused, "[i4u-stash-slot] into the pack");
    PW::CarriedItem filled = pack;
    filled.contents = {Carried("nail_ammo", "pack_2", 0, 25)};
    CHECK_MESSAGE(packed.save.body.items == std::vector<PW::CarriedItem>{filled}, "[i4u-stash-slot] into the pack's second slot");
    // A backpack into the backpack slot, what is inside it with it.
    PW::CarriedItem full = pack;
    full.contents = {Carried("nail_ammo", "pack_1", 0, 30)};
    const PC::StashMove worn = PC::TakeOutTo(rules, SaveOf({}, {{"pack_basic", 0, 0, full.contents}}), 0, character, "backpack");
    REQUIRE_MESSAGE(!worn.refused, "[i4u-stash-slot] a backpack");
    CHECK_MESSAGE(worn.save.body.items == std::vector<PW::CarriedItem>{full}, "[i4u-stash-slot-contents] what is inside it goes with it");
    // The Nailer into a pocket, its magazine with it; into the backpack's: a slot of another kind.
    const PC::PlayerSave stashedGun = SaveOf({}, {{"nailer_v2", 7, 0}});
    const PC::StashMove pocketed = PC::TakeOutTo(rules, stashedGun, 0, character, "pocket_1");
    REQUIRE_MESSAGE(!pocketed.refused, "[pvp-invui-gun-pocket] a weapon into a pocket");
    CHECK_MESSAGE(pocketed.save == SaveOf({Carried("nailer_v2", "pocket_1", 7)}, {}), "[pvp-invui-gun-pocket] with its rounds");
    CheckRefused(PC::TakeOutTo(rules, stashedGun, 0, character, "backpack"), stashedGun, PC::StashRefusalCode::WrongKind, "the Nailer into the backpack's slot");
    // A pocket another box is in: it takes what fits. Full, or another item: it goes into the stash in the other's place.
    const PC::PlayerSave taken = SaveOf({Carried("nail_ammo", "pocket_1", 0, 40)}, {{"nail_ammo", 0, 25}});
    const PC::StashMove joined = PC::TakeOutTo(rules, taken, 0, character, "pocket_1");
    CHECK_MESSAGE((joined.left == 5U && joined.save == SaveOf({Carried("nail_ammo", "pocket_1", 0, 60)}, {{"nail_ammo", 0, 5}})), "[pvp-swap-stash-merge]");
    CHECK_MESSAGE((joined.item == PC::StashedItem{"nail_ammo", 0, 20}), "[pvp-swap-stash-merge] what moved");
    const PC::PlayerSave armed = SaveOf({Carried("nailer_v2", "primary", 7)}, {{"nail_ammo", 0, 25}, {"patchwood_ak", 30, 0}});
    CHECK_MESSAGE(PC::TakeOutTo(rules, armed, 1, character, "primary").save == SaveOf({Carried("patchwood_ak", "primary", 30)}, {{"nail_ammo", 0, 25}, {"nailer_v2", 7, 0}}),
                  "[pvp-swap-stash] a weapon worn replaced from the stash");
    // No such slot, no such holder.
    CheckRefused(PC::TakeOutTo(rules, taken, 0, character, "pocket_9"), taken, PC::StashRefusalCode::NoSuchSlot, "a slot the character has not");
    const std::vector<std::size_t> nowhere{5};
    CheckRefused(PC::TakeOutTo(rules, taken, 0, nowhere, "pack_1"), taken, PC::StashRefusalCode::NoSuchSlot, "a holder not carried");
    // A pouch tree eight deep into the pack (depth 2 + 8 > 8).
    sim::ItemDefinition pouch = rules.items[*PW::FindItem(rules, "pack_basic")];
    pouch.id = "pouch";
    pouch.slots = {"pack"};
    pouch.container = {sim::EquipmentSlot{"p1", "pack"}};
    rules.items.push_back(pouch);
    PW::CarriedItem deep = Carried("pouch", "p1");
    for (int level = 0; level < 7; ++level) {
        PW::CarriedItem outer = Carried("pouch", "p1");
        outer.contents = {deep};
        deep = outer;
    }
    const PC::PlayerSave tooDeep = SaveOf({pack}, {{"pouch", 0, 0, deep.contents}});
    CheckRefused(PC::TakeOutTo(rules, tooDeep, 0, inPack, "pack_1"), tooDeep, PC::StashRefusalCode::TooDeep, "a tree that would go nine deep");
}

TEST_CASE("client: stash: an item inside a carried container put away by its place; the rest of the container stays") {
    const PW::GameRules rules = ShippedRules();
    const PW::CarriedItem box = Carried("nail_ammo", "pack_2", 0, 25);
    PW::CarriedItem pack = Carried("pack_basic", "backpack");
    pack.contents = {Carried("nail_ammo", "pack_1", 0, 10), box};
    const PC::PlayerSave save = SaveOf({Carried("nailer_v2", "primary", 7), pack}, {{"nailer_v2", 3, 0}});
    const std::vector<std::size_t> second{1, 1};
    const PC::StashMove moved = PC::PutAway(rules, save, second);
    REQUIRE_MESSAGE(!moved.refused, "[i4u-stash-path] " << PC::ToString(moved.refused->code));
    PW::CarriedItem left = pack;
    left.contents = {Carried("nail_ammo", "pack_1", 0, 10)};
    CHECK_MESSAGE(moved.save == SaveOf({Carried("nailer_v2", "primary", 7), left}, {{"nailer_v2", 3, 0}, {"nail_ammo", 0, 25}}),
                  "[i4u-stash-path] the pack's second box to the end of the stash");
    CHECK_MESSAGE((moved.item == PC::StashedItem{"nail_ammo", 0, 25}), "[i4u-stash-path] what moved");
    // By index, as before: the top of the list.
    const std::vector<std::size_t> first{0};
    CHECK_MESSAGE(PC::PutAway(rules, save, first).save == PC::PutAway(rules, save, 0).save, "[i4u-stash-path] a top-level index as the index");
    const std::vector<std::size_t> nowhere{1, 5};
    CheckRefused(PC::PutAway(rules, save, nowhere), save, PC::StashRefusalCode::NoEntry, "no item at that place", PC::StashedItem{});
    CheckRefused(PC::PutAway(rules, save, std::vector<std::size_t>{}), save, PC::StashRefusalCode::NoEntry, "no place", PC::StashedItem{});
}

TEST_CASE("client: stash: a carried item moved to another carried slot goes there whole; a slot it does not go in, a taken one or itself is refused") {
    PW::GameRules rules = ShippedRules();
    PW::CarriedItem pack = Carried("pack_basic", "backpack");
    pack.contents = {Carried("nail_ammo", "pack_1", 0, 10)};
    const PW::CarriedItem nailer = Carried("nailer_v2", "primary", 7);
    const PC::PlayerSave save = SaveOf({Carried("nail_ammo", "pocket_1", 0, 40), nailer, pack}, {});
    const std::vector<std::size_t> character;
    const std::vector<std::size_t> pocket{0};
    const std::vector<std::size_t> inPack{2};
    // A pocket's box to pocket_3: the same place in the list, its slot changed.
    const PC::StashMove across = PC::MoveCarried(rules, save, pocket, character, "pocket_3");
    REQUIRE_MESSAGE(!across.refused, "[i4u-stash-move] " << PC::ToString(across.refused->code));
    CHECK_MESSAGE(across.save == SaveOf({nailer, pack, Carried("nail_ammo", "pocket_3", 0, 40)}, {}), "[i4u-stash-move] to pocket_3");
    CHECK_MESSAGE(across.slots == std::vector<std::string>{"pocket_3"}, "[i4u-stash-move]");
    CHECK_MESSAGE((across.item == PC::StashedItem{"nail_ammo", 0, 40}), "[i4u-stash-move] what moved");
    // Into the pack, which comes after it in the list (its index as the list is before the move).
    const PC::StashMove packed = PC::MoveCarried(rules, save, pocket, inPack, "pack_2");
    REQUIRE_MESSAGE(!packed.refused, "[i4u-stash-move] into the pack " << PC::ToString(packed.refused->code));
    PW::CarriedItem filled = pack;
    filled.contents.push_back(Carried("nail_ammo", "pack_2", 0, 40));
    CHECK_MESSAGE(packed.save == SaveOf({nailer, filled}, {}), "[i4u-stash-move] the holder found after the item left the list");
    // Out of the pack to a pocket.
    const std::vector<std::size_t> packBox{2, 0};
    const PC::StashMove out = PC::MoveCarried(rules, save, packBox, character, "pocket_2");
    REQUIRE_MESSAGE(!out.refused, "[i4u-stash-move] out of the pack");
    PW::CarriedItem emptied = pack;
    emptied.contents.clear();
    CHECK_MESSAGE(out.save == SaveOf({Carried("nail_ammo", "pocket_1", 0, 40), nailer, emptied, Carried("nail_ammo", "pocket_2", 0, 10)}, {}),
                  "[i4u-stash-move] out of the pack");
    // The Nailer to the backpack's slot: another kind. A taken pocket. The pack into itself. Nothing there.
    const std::vector<std::size_t> gun{1};
    CheckRefused(PC::MoveCarried(rules, save, gun, character, "backpack"), save, PC::StashRefusalCode::WrongKind, "the Nailer into the backpack's slot",
                 PC::StashedItem{"nailer_v2", 7, 0});
    CheckRefused(PC::MoveCarried(rules, save, gun, character, "pocket_1"), save, PC::StashRefusalCode::SlotTaken, "a pocket whose box does not go in the Nailer's slot",
                 PC::StashedItem{"nailer_v2", 7, 0});
    // Onto a box with room: joined, the one emptied gone. Onto another item, each going where the other was: changed over.
    CHECK_MESSAGE(PC::MoveCarried(rules, save, packBox, character, "pocket_1").save == SaveOf({Carried("nail_ammo", "pocket_1", 0, 50), nailer, emptied}, {}),
                  "[pvp-swap-stash-merge] a carried box onto another");
    const PC::StashMove part = PC::MoveCarried(rules, SaveOf({Carried("nail_ammo", "pocket_1", 0, 50), Carried("nail_ammo", "pocket_2", 0, 25)}, {}),
                                               std::vector<std::size_t>{1}, character, "pocket_1");
    CHECK_MESSAGE((part.left == 15U && part.item.count == 10U), "[pvp-swap-stash-merge] what fits, the rest where it was");
    CHECK(part.save == SaveOf({Carried("nail_ammo", "pocket_1", 0, 60), Carried("nail_ammo", "pocket_2", 0, 15)}, {}));
    CHECK_MESSAGE(PC::MoveCarried(rules, SaveOf({Carried("nail_ammo", "pocket_1", 0, 50), Carried("nail_ammo", "pocket_2", 0, 5)}, {}), std::vector<std::size_t>{1},
                                  character, "pocket_1").save == SaveOf({Carried("nail_ammo", "pocket_1", 0, 55)}, {}), "[pvp-swap-stash-merge] the emptied one gone, not another");
    PW::CarriedItem armed = pack;
    armed.contents = {Carried("patchwood_ak", "pack_1", 30)};
    PW::CarriedItem changed = pack;
    changed.contents = {Carried("nailer_v2", "pack_1", 7)};
    CHECK_MESSAGE(PC::MoveCarried(rules, SaveOf({nailer, armed}, {}), std::vector<std::size_t>{1, 0}, character, "primary").save ==
                      SaveOf({Carried("patchwood_ak", "primary", 30), changed}, {}), "[pvp-swap-stash] carried weapons changed over");
    CheckRefused(PC::MoveCarried(rules, save, inPack, inPack, "pack_2"), save, PC::StashRefusalCode::WrongKind, "[pvp-pack-not-nested] the pack into itself",
                 PC::StashedItem{"pack_basic", 0, 0, pack.contents});
    const std::vector<std::size_t> nowhere{7};
    CheckRefused(PC::MoveCarried(rules, save, nowhere, character, "pocket_2"), save, PC::StashRefusalCode::NoEntry, "no item there");
    // Onto an item the game does not know: it goes nowhere, so the two do not change places.
    const PC::PlayerSave beside = SaveOf({nailer, Carried("mystery", "pocket_2", 0, 3)}, {});
    CheckRefused(PC::MoveCarried(rules, beside, std::vector<std::size_t>{0}, character, "pocket_2"), beside, PC::StashRefusalCode::SlotTaken, "onto an unknown item",
                 PC::StashedItem{"nailer_v2", 7, 0});
    // A pouch into its own slot, another pouch beside it in the pack: refused, not put into the other one.
    sim::ItemDefinition pouch = rules.items[*PW::FindItem(rules, "pack_basic")];
    pouch.id = "pouch";
    pouch.slots = {"pack"};
    pouch.container = {sim::EquipmentSlot{"p1", "pack"}};
    rules.items.push_back(pouch);
    PW::CarriedItem pouches = Carried("pack_basic", "backpack");
    pouches.contents = {Carried("pouch", "pack_1"), Carried("pouch", "pack_2")};
    const PC::PlayerSave nested = SaveOf({pouches}, {});
    const std::vector<std::size_t> first{0, 0};
    CheckRefused(PC::MoveCarried(rules, nested, first, first, "p1"), nested, PC::StashRefusalCode::Cycle, "a pouch into itself",
                 PC::StashedItem{"pouch", 0, 0});
}

namespace {

using Totals = std::map<std::string, std::pair<std::uint64_t, std::uint64_t>>;  // by item: the pieces (a stack's count), the rounds

void AddTo(Totals& totals, const std::string& item, const std::uint32_t rounds, const std::uint32_t count, const std::vector<PW::CarriedItem>& contents) {
    totals[item].first += count != 0 ? count : 1;
    totals[item].second += rounds;
    for (const PW::CarriedItem& inside : contents) AddTo(totals, inside.item, inside.rounds, inside.count, inside.contents);
}
Totals TotalsOf(const PC::PlayerSave& save) {
    Totals totals;
    for (const PW::CarriedItem& item : save.body.items) AddTo(totals, item.item, item.rounds, item.count, item.contents);
    for (const PC::StashedItem& item : save.stash) AddTo(totals, item.item, item.rounds, item.count, item.contents);
    return totals;
}

// What a save carries, by the slot it is in.
std::map<std::string, PW::CarriedItem> CarriedBySlot(const PC::PlayerSave& save) {
    std::map<std::string, PW::CarriedItem> slots;
    for (const PW::CarriedItem& item : save.body.items) REQUIRE_MESSAGE(slots.emplace(item.slot, item).second, "two in " << item.slot);
    return slots;
}

} // namespace

// The user's rules of 2026-12-24, as the World's (CheckPlace).
TEST_CASE("client: stash: a pack goes into a pocket with what is in it, into the stash only empty, into a pack never, and takes items where it is not worn; one stashed with items in it comes out with them") {
    const PW::GameRules rules = ShippedRules();
    const std::vector<std::size_t> character;
    const std::vector<std::size_t> first{0};
    const PW::CarriedItem empty = Carried("pack_basic", "backpack");
    PW::CarriedItem full = empty;
    full.contents = {Carried("nail_ammo", "pack_3", 0, 10)};
    const PC::StashedItem moved{"pack_basic", 0, 0, full.contents};
    const PC::PlayerSave worn = SaveOf({full, Carried("nailer_v2", "pocket_1", 7), Carried("pack_basic", "pocket_2")}, {{"pack_basic", 0, 0}});
    CheckRefused(PC::PutAway(rules, worn, 0), worn, PC::StashRefusalCode::NotEmpty, "[pvp-pack-not-empty] into the stash", moved);
    CheckRefused(PC::MoveCarried(rules, worn, first, character, "pocket_1"), worn, PC::StashRefusalCode::SlotTaken, "onto a gun, not worn in its place", moved);
    // Off into a pocket, or changed for the spare one there: what is in it with it; from there into the stash neither.
    const std::vector<std::size_t> third{2};
    PW::CarriedItem off = full;
    off.slot = "pocket_3";
    const PC::StashMove taken = PC::MoveCarried(rules, worn, first, character, "pocket_3");
    CHECK_MESSAGE((CarriedBySlot(taken.save) == CarriedBySlot(SaveOf({worn.body.items[1], worn.body.items[2], off}, {})) && taken.save.stash == worn.stash), "[pvp-pack-full-pocket] taken off");
    off.slot = "pocket_2";
    const PC::StashMove changed = PC::MoveCarried(rules, worn, third, character, "backpack");
    CHECK_MESSAGE((CarriedBySlot(changed.save) == CarriedBySlot(SaveOf({empty, worn.body.items[1], off}, {})) && changed.save.stash == worn.stash), "[pvp-pack-full-pocket] changed for a spare one");
    const auto at = static_cast<std::size_t>(std::ranges::find(changed.save.body.items, "pocket_2", &PW::CarriedItem::slot) - changed.save.body.items.begin());
    REQUIRE(at < changed.save.body.items.size());
    CheckRefused(PC::PutAway(rules, changed.save, at), changed.save, PC::StashRefusalCode::NotEmpty, "[pvp-pack-not-empty] a pocket's into the stash", moved);
    CheckRefused(PC::TakeOutTo(rules, worn, 0, character, "backpack"), worn, PC::StashRefusalCode::NotEmpty, "[pvp-pack-not-empty] changed for the stash's");
    const std::vector<std::size_t> gun{1};
    PW::CarriedItem armed = worn.body.items[2];
    armed.contents = {Carried("nailer_v2", "pack_1", 7)};
    const PC::StashMove into = PC::MoveCarried(rules, worn, gun, third, "pack_1");
    REQUIRE(!into.refused);
    CHECK_MESSAGE(into.save == SaveOf({full, armed}, {{"pack_basic", 0, 0}}), "[pvp-pack-by-name] into one in a pocket");
    CHECK_MESSAGE(CarriedBySlot(PC::MoveCarried(rules, into.save, std::vector<std::size_t>{1, 0}, character, "pocket_1").save) == CarriedBySlot(worn), "[pvp-pack-by-name] and out of it");
    CheckRefused(PC::TakeOutTo(rules, worn, 0, third, "pack_1"), worn, PC::StashRefusalCode::WrongKind, "[pvp-pack-not-nested] from the stash into one in a pocket");
    // Empty: off, into the stash, and worn from a pocket.
    const PC::PlayerSave light = SaveOf({empty, Carried("pack_basic", "pocket_2")}, {});
    CHECK_MESSAGE(PC::MoveCarried(rules, light, first, character, "pocket_3").save == SaveOf({Carried("pack_basic", "pocket_2"), Carried("pack_basic", "pocket_3")}, {}),
                  "[pvp-pack-pocket] taken off into a pocket");
    CHECK_MESSAGE(PC::PutAway(rules, light, 0).save == SaveOf({Carried("pack_basic", "pocket_2")}, {{"pack_basic", 0, 0}}), "[pvp-pack-pocket] into the stash");
    // Into the one worn: not from a pocket, nor from the stash, wherever it finds a place itself (the pockets full).
    CheckRefused(PC::MoveCarried(rules, light, std::vector<std::size_t>{1}, first, "pack_4"), light, PC::StashRefusalCode::WrongKind, "[pvp-pack-not-nested] a pocket's",
                 PC::StashedItem{"pack_basic", 0, 0});
    PC::PlayerSave filled = SaveOf({empty}, {{"pack_basic", 0, 0}});
    CheckRefused(PC::TakeOutTo(rules, filled, 0, first, "pack_4"), filled, PC::StashRefusalCode::WrongKind, "[pvp-pack-not-nested] the stash's");
    for (int n = 1; n <= 6; ++n) filled.body.items.push_back(Carried("nail_ammo", "pocket_" + std::to_string(n), 0, 60));
    CheckRefused(PC::TakeOut(rules, filled, 0), filled, PC::StashRefusalCode::NoSlot, "[pvp-pack-not-nested] the pockets full");
    // One in another already (a save of before): it comes out, to a pocket or the stash; entering with it, the entry
    // refuses it and it goes to the stash.
    PW::CarriedItem carrying = empty;
    PW::CarriedItem inner = Carried("pack_basic", "pack_4");
    inner.contents = {Carried("nail_ammo", "pack_2", 0, 20)};
    carrying.contents = {Carried("nail_ammo", "pack_1", 0, 10), inner};
    PW::CarriedItem rest = empty;
    rest.contents = {Carried("nail_ammo", "pack_1", 0, 10)};
    const PC::PlayerSave before = SaveOf({carrying}, {});
    const std::vector<std::size_t> nested{0, 1};
    PW::CarriedItem pocketed = inner;
    pocketed.slot = "pocket_1";
    const PC::StashedItem kept{"pack_basic", 0, 0, inner.contents};
    CHECK_MESSAGE(PC::MoveCarried(rules, before, nested, character, "pocket_1").save == SaveOf({rest, pocketed}, {}), "[pvp-pack-nested-old] to a pocket, what is in it with it");
    CheckRefused(PC::PutAway(rules, before, nested), before, PC::StashRefusalCode::NotEmpty, "[pvp-pack-nested-old] into the stash only empty", kept);
    PC::PlayerSave emptied = before;
    emptied.body.items[0].contents[1].contents.clear();
    CHECK_MESSAGE(PC::PutAway(rules, emptied, nested).save == SaveOf({rest}, {{"pack_basic", 0, 0}}), "[pvp-pack-nested-old] to the stash");
    PC::PlayerSave entered = before;
    PC::StashRefused(entered, before.body.items, PW::PlanCarried(rules, 1, before.body.items).refused);
    CHECK_MESSAGE(entered == SaveOf({rest}, {kept}), "[pvp-pack-nested-old] entered with");
    PC::SettleSoloGame(entered, std::vector<PW::CarriedItem>{rest}, {1, 0});
    CHECK_MESSAGE((entered.body.items == std::vector<PW::CarriedItem>{rest} && entered.stash == std::vector<PC::StashedItem>{kept}),
                  "[pvp-pack-nested-old] the game over: in the stash, the rest carried");
    CHECK_MESSAGE(PC::TakeOut(rules, entered, 0).save.body.items == (std::vector<PW::CarriedItem>{rest, pocketed}), "[pvp-pack-nested-old] and out of it");
    CHECK_MESSAGE(PC::MoveCarried(rules, SaveOf({Carried("pack_basic", "pocket_2")}, {}), first, character, "backpack").save == SaveOf({empty}, {}), "[pvp-pack-pocket] worn");
    // An old save's stash: the pack onto the gun in the pocket, the gun in its place; or wherever it finds a place itself.
    const PC::PlayerSave old = SaveOf({Carried("nailer_v2", "pocket_1", 7)}, {{"nail_ammo", 0, 5}, moved, {"patchwood_ak", 30, 0}});
    PW::CarriedItem whole = full;
    whole.slot = "pocket_1";
    const PC::StashMove out = PC::TakeOutTo(rules, old, 1, character, "pocket_1");
    REQUIRE_MESSAGE(!out.refused, "[pvp-pack-old-stash] " << PC::ToString(out.refused->code));
    CHECK_MESSAGE((out.save == SaveOf({whole}, {{"nail_ammo", 0, 5}, {"nailer_v2", 7, 0}, {"patchwood_ak", 30, 0}}) && out.item == moved), "[pvp-pack-old-stash] with what is in it");
    CHECK_MESSAGE((TotalsOf(PC::TakeOut(rules, old, 1).save) == TotalsOf(old) && PC::TakeOut(rules, old, 1).save.stash.size() == 2U), "[pvp-pack-old-stash] taken out");
    CheckRefused(PC::TakeOutTo(rules, old, 1, character, "primary"), old, PC::StashRefusalCode::WrongKind, "[pvp-pack-old-stash] a weapon's slot", moved);
}

// No slot named: the pack finds the places, as the World's Stow does (world::TakenBy).
TEST_CASE("client: stash: an item put into a pack with no slot named fills its stacks, then its first free slot; what does not fit stays where it was") {
    const PW::GameRules rules = ShippedRules();
    const std::vector<std::size_t> pack{0};
    const std::vector<std::size_t> box{1};
    PW::CarriedItem some = Carried("pack_basic", "pocket_1");
    some.contents = {Carried("nail_ammo", "pack_2", 0, 45)};
    PW::CarriedItem filled = some;
    filled.contents = {Carried("nail_ammo", "pack_2", 0, 60), Carried("nail_ammo", "pack_1", 0, 35)};
    const PC::StashMove carried = PC::MoveCarried(rules, SaveOf({some, Carried("nail_ammo", "pocket_2", 0, 50)}, {}), box, pack, std::nullopt);
    REQUIRE(!carried.refused);
    CHECK_MESSAGE((carried.save == SaveOf({filled}, {}) && carried.slots == std::vector<std::string>{"pack_2", "pack_1"} && carried.left == 0U), "[pvp-stow-save] carried");
    const PC::StashMove taken = PC::TakeOutTo(rules, SaveOf({some}, {{"nail_ammo", 0, 50}}), 0, pack, std::nullopt);
    REQUIRE(!taken.refused);
    CHECK_MESSAGE((taken.save == SaveOf({filled}, {}) && taken.slots == carried.slots && taken.item.count == 50U), "[pvp-stow-save] from the stash");
    // Room for 15 alone.
    for (int n = 1; n <= 18; ++n) {
        if (n != 2) some.contents.push_back(Carried("nail_ammo", "pack_" + std::to_string(n), 0, 60));
    }
    PW::CarriedItem full = some;
    full.contents[0].count = 60;
    const PC::StashMove part = PC::MoveCarried(rules, SaveOf({some, Carried("nail_ammo", "pocket_2", 0, 50)}, {}), box, pack, std::nullopt);
    CHECK_MESSAGE((part.save == SaveOf({full, Carried("nail_ammo", "pocket_2", 0, 35)}, {}) && part.left == 35U && part.item.count == 15U), "[pvp-stow-save-left] carried");
    const PC::StashMove rest = PC::TakeOutTo(rules, SaveOf({some}, {{"rifle_ammo", 0, 1}, {"nail_ammo", 0, 50}, {"rifle_ammo", 0, 2}}), 1, pack, std::nullopt);
    CHECK_MESSAGE((rest.save == SaveOf({full}, {{"rifle_ammo", 0, 1}, {"nail_ammo", 0, 35}, {"rifle_ammo", 0, 2}}) && rest.left == 35U && rest.item.count == 15U), "[pvp-stow-save-left] from the stash, in its place there");
    const PC::PlayerSave none = SaveOf({full, Carried("nail_ammo", "pocket_2", 0, 50)}, {{"nail_ammo", 0, 50}});
    CheckRefused(PC::MoveCarried(rules, none, box, pack, std::nullopt), none, PC::StashRefusalCode::SlotTaken, "[pvp-stow-save-full]");
    CheckRefused(PC::TakeOutTo(rules, none, 0, pack, std::nullopt), none, PC::StashRefusalCode::SlotTaken, "[pvp-stow-save-full] the stash's");
    const PC::PlayerSave packs = SaveOf({Carried("pack_basic", "pocket_1"), Carried("pack_basic", "pocket_2")}, {{"pack_basic", 0, 0}});
    CheckRefused(PC::MoveCarried(rules, packs, box, pack, std::nullopt), packs, PC::StashRefusalCode::WrongKind, "[pvp-pack-not-nested] stowed");
    CheckRefused(PC::TakeOutTo(rules, packs, 0, pack, std::nullopt), packs, PC::StashRefusalCode::WrongKind, "[pvp-pack-not-nested] the stash's stowed");
    CheckRefused(PC::MoveCarried(rules, packs, box, std::vector<std::size_t>{}, std::nullopt), packs, PC::StashRefusalCode::NoSuchSlot, "[pvp-stow-root] the character is no pack");
    const PC::PlayerSave loose = SaveOf({}, {{"nail_ammo", 0, 5}});
    CheckRefused(PC::TakeOutTo(rules, loose, 0, std::vector<std::size_t>{}, std::nullopt), loose, PC::StashRefusalCode::NoSuchSlot, "[pvp-stow-root] nor for the stash's");
}

TEST_CASE("client: stash: a move to the save writes it once and nothing else of it; what moves nothing, or a save that does not read, is not written") {
    const PW::GameRules rules = ShippedRules();
    SaveFolder folder;
    const PC::PlayerSave start = SaveOf({Carried("nailer_v2", "primary", 7)}, {{"nail_ammo", 0, 30}});
    REQUIRE(PC::WriteSave(folder.Path(), start).has_value());

    const auto put = PC::PutAwayInSave(folder.Path(), rules, 0);
    REQUIRE_MESSAGE(put.has_value(), "[st-save]");
    REQUIRE_MESSAGE(!put->refused, "[st-save]");
    auto read = PC::ReadSave(folder.Path());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == SaveOf({}, {{"nail_ammo", 0, 30}, {"nailer_v2", 7, 0}}), "[st-save] put away, written; the record and the entry as they were");

    const auto taken = PC::TakeOutOfSave(folder.Path(), rules, 0);
    REQUIRE_MESSAGE(taken.has_value(), "[st-save]");
    REQUIRE_MESSAGE(!taken->refused, "[st-save]");
    read = PC::ReadSave(folder.Path());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == SaveOf({Carried("nail_ammo", "pocket_1", 0, 30)}, {{"nailer_v2", 7, 0}}), "[st-save] taken out, written");

    // Laid out otherwise than WriteSave lays it out: written again, it would change.
    const std::string relaid = folder.Bytes() + "\n  \n";
    folder.Put(relaid);
    const auto none = PC::TakeOutOfSave(folder.Path(), rules, 5);
    REQUIRE_MESSAGE(none.has_value(), "[st-save]");
    CHECK_MESSAGE(none->refused.has_value(), "[st-save] no item there");
    CHECK_MESSAGE(folder.Bytes() == relaid, "[st-save] what moves nothing is not written");

    // By place: a carried item moved, and put away.
    REQUIRE(PC::WriteSave(folder.Path(), SaveOf({Carried("nail_ammo", "pocket_1", 0, 30)}, {})).has_value());
    const std::vector<std::size_t> character;
    const std::vector<std::size_t> first{0};
    const auto across = PC::MoveCarriedInSave(folder.Path(), rules, first, character, "pocket_4", "nail_ammo");
    REQUIRE_MESSAGE((across.has_value() && !across->refused), "[st-save] moved");
    read = PC::ReadSave(folder.Path());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == SaveOf({Carried("nail_ammo", "pocket_4", 0, 30)}, {}), "[st-save] moved, written");
    const auto away = PC::PutAwayInSave(folder.Path(), rules, first, "nail_ammo");
    REQUIRE_MESSAGE((away.has_value() && !away->refused), "[st-save] put away by place");
    read = PC::ReadSave(folder.Path());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == SaveOf({}, {{"nail_ammo", 0, 30}}), "[st-save] put away by place, written");

    // Into a pack, no slot named, and out of it into the stash: the match the list is in stays as it was.
    REQUIRE(PC::WriteSave(folder.Path(), SaveOf({Carried("pack_basic", "pocket_1"), Carried("nail_ammo", "pocket_2", 0, 30)}, {{"nail_ammo", 0, 20}})).has_value());
    const auto stowed = PC::MoveCarriedInSave(folder.Path(), rules, std::vector<std::size_t>{1}, first, std::nullopt, "nail_ammo");
    REQUIRE_MESSAGE((stowed.has_value() && !stowed->refused), "[pvp-stow-save-written]");
    const auto out = PC::TakeOutToSave(folder.Path(), rules, 0, first, std::nullopt, "nail_ammo");
    REQUIRE_MESSAGE((out.has_value() && !out->refused), "[pvp-stow-save-written] the stash's");
    PW::CarriedItem pack = Carried("pack_basic", "pocket_1");
    pack.contents = {Carried("nail_ammo", "pack_1", 0, 50)};
    read = PC::ReadSave(folder.Path());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == SaveOf({pack}, {}), "[pvp-stow-save-written] both in the pack");
    const auto back = PC::PutAwayInSave(folder.Path(), rules, std::vector<std::size_t>{0, 0}, "nail_ammo");
    REQUIRE_MESSAGE((back.has_value() && !back->refused), "[pvp-stow-save-written] out of the pack");
    read = PC::ReadSave(folder.Path());
    REQUIRE(read.has_value());
    CHECK_MESSAGE(*read == SaveOf({Carried("pack_basic", "pocket_1")}, {{"nail_ammo", 0, 50}}), "[pvp-stow-save-written] out of the pack");

    folder.Put("{ not a save");
    CHECK_FALSE_MESSAGE(PC::PutAwayInSave(folder.Path(), rules, 0).has_value(), "[st-save] a save that does not read");
    CHECK_FALSE_MESSAGE(PC::TakeOutOfSave(folder.Path(), rules, 0).has_value(), "[st-save] a save that does not read");
    CHECK_MESSAGE(folder.Bytes() == "{ not a save", "[st-save] a save that does not read is not written");
}

TEST_CASE("client: stash: a move is of the item the page showed: another at that place by now is refused, and the save not written") {
    const PW::GameRules rules = ShippedRules();
    SaveFolder folder;
    REQUIRE(PC::WriteSave(folder.Path(), SaveOf({Carried("nail_ammo", "pocket_1", 0, 30)}, {{"nail_ammo", 0, 20}})).has_value());
    const std::string before = folder.Bytes();
    const std::vector<std::size_t> character;
    const std::vector<std::size_t> first{0};
    const auto refused = [](const auto& moved) { return moved.has_value() && moved->refused && moved->refused->code == PC::StashRefusalCode::NoEntry; };
    CHECK_MESSAGE(refused(PC::PutAwayInSave(folder.Path(), rules, first, "nailer_v2")), "[pvp-invui-stash-same]");
    CHECK_MESSAGE(refused(PC::MoveCarriedInSave(folder.Path(), rules, first, character, "pocket_4", "nailer_v2")), "[pvp-invui-stash-same]");
    CHECK_MESSAGE(refused(PC::TakeOutToSave(folder.Path(), rules, 0, character, "pocket_4", "nailer_v2")), "[pvp-invui-stash-same]");
    CHECK_MESSAGE(folder.Bytes() == before, "[pvp-invui-stash-same] not written");
    const auto taken = PC::TakeOutToSave(folder.Path(), rules, 0, character, "pocket_4", "nail_ammo");
    CHECK_MESSAGE((taken.has_value() && !taken->refused), "[pvp-invui-stash-same] the item shown moves");
}

// The Match has the carried items and the save has them too (Unsettled): whatever moved here would be there twice, or gone,
// once that game is over.
TEST_CASE("client: stash: while the carried list is handed in without a receipt, no move is done to the save, whichever it is") {
    const PW::GameRules rules = ShippedRules();
    SaveFolder folder;
    PW::CarriedItem pack = Carried("pack_basic", "pocket_2");
    pack.contents = {Carried("nail_ammo", "pack_1", 0, 5)};
    PC::PlayerSave save = SaveOf({Carried("nail_ammo", "pocket_1", 0, 30), pack}, {{"nail_ammo", 0, 20}});
    save.body.match->received = false;
    CHECK_MESSAGE(PC::Unsettled(save), "[qc-unsettled-stash]");
    REQUIRE(PC::WriteSave(folder.Path(), save).has_value());
    const std::string before = folder.Bytes();
    const std::vector<std::size_t> character;
    const std::vector<std::size_t> first{0};
    const auto refused = [](const auto& moved) { return moved.has_value() && moved->refused && moved->refused->code == PC::StashRefusalCode::Unsettled; };
    CHECK_MESSAGE(refused(PC::PutAwayInSave(folder.Path(), rules, 0)), "[qc-unsettled-stash] put away");
    CHECK_MESSAGE(refused(PC::PutAwayInSave(folder.Path(), rules, first, "nail_ammo")), "[qc-unsettled-stash] put away by place");
    CHECK_MESSAGE(refused(PC::MoveCarriedInSave(folder.Path(), rules, first, character, "pocket_4", "nail_ammo")), "[qc-unsettled-stash] moved");
    CHECK_MESSAGE(refused(PC::TakeOutOfSave(folder.Path(), rules, 0)), "[qc-unsettled-stash] taken out");
    CHECK_MESSAGE(refused(PC::TakeOutToSave(folder.Path(), rules, 0, character, "pocket_4", "nail_ammo")), "[qc-unsettled-stash] taken out to a place");
    const std::vector<std::size_t> second{1};
    CHECK_MESSAGE(refused(PC::MoveCarriedInSave(folder.Path(), rules, first, second, std::nullopt, "nail_ammo")), "[pvp-stow-unsettled] into a pack");
    CHECK_MESSAGE(refused(PC::TakeOutToSave(folder.Path(), rules, 0, second, std::nullopt, "nail_ammo")), "[pvp-stow-unsettled] the stash's into a pack");
    CHECK_MESSAGE(refused(PC::PutAwayInSave(folder.Path(), rules, std::vector<std::size_t>{1, 0}, "nail_ammo")), "[pvp-stow-unsettled] out of a pack");
    CHECK_MESSAGE(folder.Bytes() == before, "[qc-unsettled-stash] not written");
    // The game given up: the list is the player's again. No entry at all: it always was.
    PC::AbandonEntry(save, save.body.match->request, {1, 0});
    CHECK_FALSE_MESSAGE(PC::Unsettled(save), "[qc-unsettled-stash] given up");
    REQUIRE(PC::WriteSave(folder.Path(), save).has_value());
    const auto away = PC::PutAwayInSave(folder.Path(), rules, 0);
    CHECK_MESSAGE((away.has_value() && !away->refused), "[qc-unsettled-stash] given up: it moves");
}

// J8: a save from when the character had four pockets and the pack six slots.
TEST_CASE("client: stash: a save of the slots there were before reads, and each item stands in the slot it names") {
    SaveFolder folder;
    folder.Put(R"({"version":2,"carried":[{"item":"nailer_v2","slot":"primary","rounds":7},{"item":"nail_ammo","slot":"pocket_1","count":60},)"
               R"({"item":"nail_ammo","slot":"pocket_4","count":10},{"item":"pack_basic","slot":"backpack","contents":[{"item":"nail_ammo","slot":"pack_6","count":5}]}],)"
               R"("stash":[],"record":{"games":1,"deaths":2}})");
    const auto read = PC::ReadSave(folder.Path());
    REQUIRE_MESSAGE(read.has_value(), "[pvp-invui-old-save]");
    REQUIRE(read->body.items.size() == 4U);
    // What the shipped game does with it on entry: every item has its slot, none is refused.
    const PW::CarriedPlan plan = PW::PlanCarried(PW::GameRulesOf(*ContentAsShipped(), PW::RuleTables{}, 0), 1, read->body.items);
    CHECK_MESSAGE(plan.refused.empty(), "[pvp-invui-old-save] refused: " << plan.refused.size());
    CHECK_MESSAGE(plan.items.size() == 5U, "[pvp-invui-old-save] with the pack's: " << plan.items.size());
}

// The safehouse's items are in the save alone (pvp-safehouse-body declaration 3.2, J5): whatever is done to it, of each
// item, its rounds and its count there is what there was and what the merchant gave.
TEST_CASE("client: stash: any order of moves, put-aways, take-outs and a merchant's gifts loses nothing and makes nothing") {
    const PW::GameRules rules = ShippedRules();
    const PC::MerchantOffer offer{"kit", "Kit", {{*PW::FindItem(rules, "nailer_v2"), 12, 0}, {*PW::FindItem(rules, "nail_ammo"), 0, 60}, {*PW::FindItem(rules, "pack_basic"), 0, 0}}};
    std::size_t pocketed = 0;  // the steps a pack is carried not worn, with items in it
    for (std::uint32_t seed = 1; seed <= 8; ++seed) {
        CAPTURE(seed);
        std::mt19937 random(seed);
        const auto below = [&](const std::size_t n) { return static_cast<std::size_t>(random() % n); };
        // With a pack worn, and without.
        PC::PlayerSave save = SaveOf({Carried("patchwood_ak", "primary", 7), Carried("nail_ammo", "pocket_1", 0, 40)}, {{"nail_ammo", 0, 25}, {"rifle_ammo", 0, 13}});
        if (seed % 2 == 0) save.body.items.push_back({"pack_basic", "backpack", 0, 0, {Carried("nailer_v2", "pack_4", 3)}});
        save.stash.push_back({"pack_basic", 0, 0, {Carried("rifle_ammo", "pack_1", 0, 9)}});
        SaveFolder folder;
        REQUIRE(PC::WriteSave(folder.Path(), save).has_value());
        Totals expected = TotalsOf(save);
        std::size_t moved = 0;
        std::size_t given = 0;
        for (int step = 0; step < 200; ++step) {
            CAPTURE(step);
            // A carried item: one of the list, or of what is inside it.
            std::vector<std::size_t> item;
            if (!save.body.items.empty()) {
                item.push_back(below(save.body.items.size()));
                if (const auto& inside = save.body.items[item[0]].contents; !inside.empty() && below(3) != 0) item.push_back(below(inside.size()));
            }
            // A place: one of the character's, or of the first pack worn.
            std::vector<std::size_t> holder;
            std::optional<std::string> slot = rules.characters.Player().equipmentSlots[below(rules.characters.Player().equipmentSlots.size())].name;
            for (std::size_t i = 0; i < save.body.items.size(); ++i) {
                if (save.body.items[i].item != "pack_basic" || below(2) == 0) continue;
                holder = {i};
                slot = below(3) == 0 ? std::nullopt : std::optional("pack_" + std::to_string(1 + below(18)));
                break;
            }
            const std::size_t kind = below(8);
            if (kind == 0) {
                if (given == 5) continue;
                const auto gift = PC::GiveOfferToSave(folder.Path(), rules, offer);
                REQUIRE(gift.has_value());
                if (gift->refused) continue;
                ++given;
                expected["nailer_v2"].first += 1;
                expected["nailer_v2"].second += 12;
                expected["nail_ammo"].first += 60;
                expected["pack_basic"].first += 1;
            } else {
                const bool fromStash = kind >= 3 && kind <= 5;
                if (!fromStash && item.empty()) continue;
                const std::size_t index = below(save.stash.size() + 1);
                const PW::CarriedItem* carried = item.empty() ? nullptr : &save.body.items[item[0]];
                if (item.size() == 2) carried = &carried->contents[item[1]];
                const std::string shown = !fromStash ? carried->item : index < save.stash.size() ? save.stash[index].item : std::string();
                const auto move = kind == 3 ? PC::TakeOutOfSave(folder.Path(), rules, index)
                                  : fromStash ? PC::TakeOutToSave(folder.Path(), rules, index, holder, slot, shown)
                                  : kind <= 2 ? PC::PutAwayInSave(folder.Path(), rules, item, shown)
                                              : PC::MoveCarriedInSave(folder.Path(), rules, item, holder, slot, shown);
                REQUIRE(move.has_value());
                moved += move->refused ? 0 : 1;
            }
            // Each step from the file, as a game opened again there reads it.
            auto read = PC::ReadSave(folder.Path());
            REQUIRE(read.has_value());
            save = std::move(*read);
            REQUIRE_MESSAGE(TotalsOf(save) == expected, "[pvp-wear-conserved]");
            // What the save carries is all worn: nothing in it the entry refuses.
            CHECK_MESSAGE(PW::PlanCarried(rules, 1, save.body.items).refused.empty(), "[pvp-wear-conserved] wearable");
            pocketed += static_cast<std::size_t>(std::ranges::count_if(save.body.items, [](const PW::CarriedItem& each) { return each.item == "pack_basic" && each.slot != "backpack" && !each.contents.empty(); }));
        }
        CHECK_MESSAGE((moved > 40 && given > 0), "[pvp-wear-conserved] moves done: " << moved << ", gifts " << given);
    }
    CHECK_MESSAGE(pocketed > 0, "[pvp-pack-full-pocket] a pack carried, not worn");
}
