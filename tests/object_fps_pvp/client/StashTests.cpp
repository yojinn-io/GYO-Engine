// The stash page's moves (client/Stash.hpp; safehouse phase 1 declaration section 4): a carried item put away goes whole
// to the end of the stash; a stashed one taken out goes into the carried list by the pickup's rule, what fits of it, the
// rest of a stack staying; what moves nothing says why and leaves the save as it was. The rest of the save never changes.
#include <doctest/doctest.h>

#include "SaveFolder.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/client/Stash.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include <optional>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;
namespace PC = object_fps_pvp::client;
namespace sim = object_fps_pvp::sim;

namespace {

// The rules a World plays the shipped content with (only the items and the character's slots matter here): primary
// takes the Nailer (a magazine of 12), secondary the rifle, pocket_1 to pocket_4 the boxes (60 to a stack).
PW::GameRules ShippedRules() { return PW::GameRulesOf(*ShippedContent(), PW::RuleTables{}, 0); }

PW::CarriedItem Carried(const std::string& item, const std::string& slot, const std::uint32_t rounds = 0, const std::uint32_t count = 0) {
    return PW::CarriedItem{item, slot, rounds, count};
}

// A save with a record and an entry (neither is a move's to change), carrying and stashing what it is given.
PC::PlayerSave SaveOf(std::vector<PW::CarriedItem> carried, std::vector<PC::StashedItem> stash) {
    PC::PlayerSave save;
    save.carried = std::move(carried);
    save.stash = std::move(stash);
    save.record = {3, 2};
    save.entry = PC::SaveEntry{10, 11, 12, PC::EntryAddress{"127.0.0.1:1"}, std::nullopt, false};
    return save;
}

// The four pockets full of boxes.
std::vector<PW::CarriedItem> FullPockets() {
    return {Carried("nail_ammo", "pocket_1", 0, 60), Carried("nail_ammo", "pocket_2", 0, 60), Carried("nail_ammo", "pocket_3", 0, 60),
            Carried("nail_ammo", "pocket_4", 0, 60)};
}

void CheckRefused(const PC::StashMove& move, const PC::PlayerSave& save, const PC::StashRefusalCode code, const char* text) {
    const std::string what(text); // doctest writes a const char* in a _MESSAGE as a number
    REQUIRE_MESSAGE(move.refused.has_value(), "[st-take-refused] " << what);
    CHECK_MESSAGE(move.refused->code == code, "[st-take-refused] " << what << ": " << PC::ToString(move.refused->code));
    CHECK_MESSAGE(move.save == save, "[st-take-refused] " << what << ": the save as it was");
    CHECK_MESSAGE(move.slots.empty(), "[st-take-refused] " << what);
    const PC::StashedItem item = save.stash.empty() ? PC::StashedItem{} : save.stash[0];
    CHECK_MESSAGE(move.item == item, "[st-take-refused] " << what << ": the item as the save has it, " << move.item.item);
}

} // namespace

TEST_CASE("client: stash: putting away moves the carried item whole, its state with it, to the end of the stash") {
    const PC::PlayerSave save = SaveOf({Carried("nailer_v2", "primary", 7), Carried("nail_ammo", "pocket_1", 0, 40)}, {{"nail_ammo", 0, 5}});
    const PC::StashMove weapon = PC::PutAway(save, 0);
    REQUIRE_MESSAGE(!weapon.refused, "[st-put]");
    PC::PlayerSave expected = SaveOf({Carried("nail_ammo", "pocket_1", 0, 40)}, {{"nail_ammo", 0, 5}, {"nailer_v2", 7, 0}});
    CHECK_MESSAGE(weapon.save == expected, "[st-put] the Nailer and its 7 rounds to the stash's end; the record and the entry as they were");
    CHECK_MESSAGE((weapon.item == PC::StashedItem{"nailer_v2", 7, 0}), "[st-put] what moved");
    // A box joins no stack of the stash: the stash has none.
    const PC::StashMove box = PC::PutAway(weapon.save, 0);
    REQUIRE_MESSAGE(!box.refused, "[st-put]");
    expected = SaveOf({}, {{"nail_ammo", 0, 5}, {"nailer_v2", 7, 0}, {"nail_ammo", 0, 40}});
    CHECK_MESSAGE(box.save == expected, "[st-put] the box after the others, its count with it");
    CHECK_MESSAGE((box.item == PC::StashedItem{"nail_ammo", 0, 40}), "[st-put] what moved");
    // An item the game does not know is put away as any (no rule is asked).
    const PC::StashMove unknown = PC::PutAway(SaveOf({Carried("mystery", "pocket_9", 2, 3)}, {}), 0);
    REQUIRE_MESSAGE(!unknown.refused, "[st-put] an unknown item");
    CHECK_MESSAGE(unknown.save == SaveOf({}, {{"mystery", 2, 3}}), "[st-put] an unknown item");
    // No item at that place: nothing moves.
    const PC::StashMove none = PC::PutAway(save, 2);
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
    const PC::PlayerSave slotTaken = SaveOf({Carried("nailer_v2", "primary", 3)}, {{"nailer_v2", 12, 0}});
    CheckRefused(PC::TakeOut(rules, slotTaken, 0), slotTaken, PC::StashRefusalCode::NoSlot, "primary taken");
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

    const PC::StashMove put = PC::PutAway(SaveOf({pack}, {}), 0);
    REQUIRE_MESSAGE(!put.refused, "[st-contents]");
    CHECK_MESSAGE(put.save == SaveOf({}, {stashedPack}), "[st-contents] put away: the backpack and what is inside it to the stash");
    CHECK_MESSAGE(put.item == stashedPack, "[st-contents] what moved");

    const PC::StashMove taken = PC::TakeOut(rules, SaveOf({}, {stashedPack}), 0);
    REQUIRE_MESSAGE(!taken.refused, "[st-contents] " << (taken.refused ? taken.refused->detail : ""));
    CHECK_MESSAGE(taken.save == SaveOf({pack}, {}), "[st-contents] taken out: the backpack in its slot, what is inside it with it");
    CHECK_MESSAGE(taken.slots == std::vector<std::string>{"backpack"}, "[st-contents]");
    CHECK_MESSAGE(taken.item == stashedPack, "[st-contents] what moved");

    const PC::StashMove box = PC::TakeOut(rules, SaveOf({pack}, {{"nail_ammo", 0, 10}}), 0);
    REQUIRE_MESSAGE(!box.refused, "[st-contents]");
    REQUIRE(box.save.carried.size() == 2U);
    CHECK_MESSAGE(box.save.carried[0] == pack, "[st-contents] the carried backpack and what is inside it as they were");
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
    CHECK_MESSAGE(packed.save.carried == std::vector<PW::CarriedItem>{filled}, "[i4u-stash-slot] into the pack's second slot");
    // A backpack into the backpack slot, what is inside it with it.
    PW::CarriedItem full = pack;
    full.contents = {Carried("nail_ammo", "pack_1", 0, 30)};
    const PC::StashMove worn = PC::TakeOutTo(rules, SaveOf({}, {{"pack_basic", 0, 0, full.contents}}), 0, character, "backpack");
    REQUIRE_MESSAGE(!worn.refused, "[i4u-stash-slot] a backpack");
    CHECK_MESSAGE(worn.save.carried == std::vector<PW::CarriedItem>{full}, "[i4u-stash-slot-contents] what is inside it goes with it");
    // The Nailer into a pocket: a slot of another kind.
    CheckRefused(PC::TakeOutTo(rules, SaveOf({}, {{"nailer_v2", 7, 0}}), 0, character, "pocket_1"), SaveOf({}, {{"nailer_v2", 7, 0}}),
                 PC::StashRefusalCode::WrongKind, "a weapon into a pocket");
    // A pocket another box is in (the stash's box joins no stack this way).
    const PC::PlayerSave taken = SaveOf({Carried("nail_ammo", "pocket_1", 0, 10)}, {{"nail_ammo", 0, 25}});
    CheckRefused(PC::TakeOutTo(rules, taken, 0, character, "pocket_1"), taken, PC::StashRefusalCode::SlotTaken, "a pocket with a box in it");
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

TEST_CASE("client: stash: a move to the save writes it once and nothing else of it; what moves nothing, or a save that does not read, is not written") {
    const PW::GameRules rules = ShippedRules();
    SaveFolder folder;
    const PC::PlayerSave start = SaveOf({Carried("nailer_v2", "primary", 7)}, {{"nail_ammo", 0, 30}});
    REQUIRE(PC::WriteSave(folder.Path(), start).has_value());

    const auto put = PC::PutAwayInSave(folder.Path(), 0);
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

    folder.Put("{ not a save");
    CHECK_FALSE_MESSAGE(PC::PutAwayInSave(folder.Path(), 0).has_value(), "[st-save] a save that does not read");
    CHECK_FALSE_MESSAGE(PC::TakeOutOfSave(folder.Path(), rules, 0).has_value(), "[st-save] a save that does not read");
    CHECK_MESSAGE(folder.Bytes() == "{ not a save", "[st-save] a save that does not read is not written");
}
