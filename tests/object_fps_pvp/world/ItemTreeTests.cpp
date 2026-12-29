// The tree of what a holder carries (world/ItemTree.hpp): read once down HeldItems, each item with its real holder;
// depths from the root, heights down; a subtree moved by its top item alone.

#include <doctest/doctest.h>

#include "ItemTestSupport.hpp"

#include "object_fps_pvp/world/ItemTree.hpp"

#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

std::vector<K::EntityId> IdsOf(const std::vector<const PW::HeldEntry*>& entries) {
    std::vector<K::EntityId> ids;
    for (const PW::HeldEntry* entry : entries) ids.push_back(entry->id);
    return ids;
}

} // namespace

TEST_CASE("world: item tree: Of reads a player's tree once, each item in its real holder; depth from the root, height down") {
    ItemMatch match;
    const std::uint32_t pouch = AddPouch(match.World());
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const K::EntityId player = match.Carrying({});
    const K::EntityId pack = match.Put(*PW::FindItem(rules, "pack_basic"), player, kBackpack);
    const K::EntityId inner = match.Put(pouch, pack, 2);
    const K::EntityId nails = match.Put(*PW::FindItem(rules, "nail_ammo"), inner, 1, 30);
    match.Run(2);
    K::World& world = match.World();
    const PW::ItemTree tree = PW::ItemTree::OfPlayer(rules, world, world, world, player);
    REQUIRE(tree.Entries().size() == 3);
    REQUIRE_MESSAGE(tree.Find(pack)->in == player, "[tree-real-holder] the pack is in the player itself, by its id");
    REQUIRE_MESSAGE(tree.Find(inner)->in == pack, "[tree-real-holder] the pouch in the pack");
    CHECK(tree.Find(nails)->in == inner);
    CHECK(tree.Find(nails)->count == 30U);
    CHECK_MESSAGE((tree.DepthOf(player) == 0 && tree.DepthOf(pack) == 1 && tree.DepthOf(inner) == 2), "[tree-depth] the root 0, one deeper per holder");
    CHECK_MESSAGE((tree.HeightOf(nails) == 1 && tree.HeightOf(inner) == 2 && tree.HeightOf(pack) == 3 && tree.HeightOf(player) == 4),
                  "[tree-height] 1: holds nothing; the root's: its whole tree");
    CHECK((tree.Within(inner, pack) && tree.Within(pack, pack) && !tree.Within(pack, inner)));
    // The places: the character's slots (the root's depth), then the pack's, then the pouch's (each its holder's depth).
    const std::vector<PW::HeldPlace> places = tree.Places();
    REQUIRE(places.size() == rules.characters.Player().equipmentSlots.size() + 18 + 1);
    CHECK((places[kBackpack - 1].holder == player && places[kBackpack - 1].depth == 0));
    CHECK((places[rules.characters.Player().equipmentSlots.size()].holder == pack && places[rules.characters.Player().equipmentSlots.size()].depth == 1));
    CHECK_MESSAGE((places.back().holder == inner && places.back().depth == 2), "[tree-places] a holder's places at the holder's depth");
    CHECK((IdsOf(tree.InPlaceOrder()) == std::vector<K::EntityId>{pack, inner, nails}));
    CHECK_MESSAGE(tree.ShutAway().empty(), "[tree-shut-away] worn: nothing in it is");
    // A pack in a pocket: in none of the places what is in it, that after them, a container's own before what is inside it.
    const K::EntityId spare = match.Put(*PW::FindItem(rules, "pack_basic"), player, kPocket1);
    const K::EntityId late = match.Put(*PW::FindItem(rules, "nail_ammo"), spare, 5, 10);
    const K::EntityId nested = match.Put(pouch, spare, 2);
    const K::EntityId innermost = match.Put(pouch, nested, 1);
    match.Run(2);
    const PW::ItemTree two = PW::ItemTree::OfPlayer(rules, world, world, world, player);
    CHECK_MESSAGE((IdsOf(two.InPlaceOrder()) == std::vector<K::EntityId>{spare, pack, inner, nails}), "[tree-shut-away] in no place");
    CHECK_MESSAGE((IdsOf(two.ShutAway()) == std::vector<K::EntityId>{nested, late, innermost}), "[tree-shut-away] by slot");
    // A container on the ground: a root of depth 1 (where it goes when picked up).
    const K::EntityId lying = match.Lay(*PW::FindItem(rules, "pack_basic"), {7.5F, 0.0F, 6.0F});
    const K::EntityId inside = match.Put(*PW::FindItem(rules, "nail_ammo"), lying, 1, 5);
    match.Run(2);
    const PW::ItemTree ground = PW::ItemTree::OfGround(rules, world, world, world, lying, *PW::FindItem(rules, "pack_basic"));
    CHECK_MESSAGE((ground.DepthOf(lying) == 1 && ground.DepthOf(inside) == 2), "[tree-depth] a container on the ground starts at 1");
    CHECK(ground.Find(inside)->in == lying);
    // No deeper than kMaxCarriedDepth, counted from the root's depth: below a container on the ground, one level fewer
    // than below a player.
    const std::uint32_t packDefinition = *PW::FindItem(rules, "pack_basic");
    const K::EntityId deep = match.Lay(packDefinition, {7.5F, 0.0F, 7.5F});
    std::vector<K::EntityId> chain;
    K::EntityId holder = deep;
    for (std::uint32_t at = 2; at <= PW::kMaxCarriedDepth + 1; ++at) chain.push_back(holder = match.Put(packDefinition, holder, 1));
    match.Run(2);
    const PW::ItemTree deepTree = PW::ItemTree::OfGround(rules, world, world, world, deep, packDefinition);
    CHECK_MESSAGE(deepTree.Find(chain[chain.size() - 2]) != nullptr, "[tree-max-depth] an item at kMaxCarriedDepth is in the tree");
    CHECK_MESSAGE(deepTree.Find(chain.back()) == nullptr, "[tree-max-depth] one deeper is not");
}

TEST_CASE("world: item tree: a subtree taken from one tree joins another by its top item alone") {
    PW::GameRules rules = MatchRules(*ShippedContent());
    sim::ItemDefinition pouchDefinition = rules.items[*PW::FindItem(rules, "pack_basic")];
    pouchDefinition.id = "pouch";
    pouchDefinition.slots = {"pack"};
    pouchDefinition.container = {sim::EquipmentSlot{"p1", "pack"}};
    rules.items.push_back(pouchDefinition);
    const PW::Item pack{*PW::FindItem(rules, "pack_basic")};
    const PW::Item pouch{static_cast<std::uint32_t>(rules.items.size() - 1)};
    const PW::Item nails{*PW::FindItem(rules, "nail_ammo")};
    PW::ItemTree from(rules, 1, rules.characters.Player().equipmentSlots, 0, {{10, kBackpack, pack, std::nullopt, 1}, {11, 2, pouch, std::nullopt, 10}, {12, 1, nails, 30, 11}});
    PW::ItemTree into(rules, 2, rules.characters.Player().equipmentSlots, 0, {{20, kBackpack, pack, std::nullopt, 2}});
    std::vector<PW::HeldEntry> moved = from.Take(11);
    REQUIRE(moved.size() == 2);
    CHECK_MESSAGE(moved.front().id == 11, "[tree-take] the item first");
    CHECK((from.Find(11) == nullptr && from.Find(12) == nullptr && from.HeightOf(10) == 1));
    into.Graft(std::move(moved), 20, 3);
    REQUIRE_MESSAGE((into.Find(11)->in == 20 && into.Find(11)->slot == 3), "[tree-graft] the top item takes the holder and slot");
    CHECK_MESSAGE((into.Find(12)->in == 11 && into.Find(12)->slot == 1), "[tree-graft] what is inside it is as it was");
    CHECK((into.DepthOf(11) == 2 && into.HeightOf(20) == 3 && into.HeightOf(2) == 4));
}

TEST_CASE("world: item tree: after its changes a tree answers as one read anew from its entries") {
    PW::GameRules rules = MatchRules(*ShippedContent());
    sim::ItemDefinition pouchDefinition = rules.items[*PW::FindItem(rules, "pack_basic")];
    pouchDefinition.id = "pouch";
    pouchDefinition.slots = {"pack"};
    pouchDefinition.container = {sim::EquipmentSlot{"p1", "pack"}, sim::EquipmentSlot{"p2", "pack"}};
    rules.items.push_back(pouchDefinition);
    const PW::Item pack{*PW::FindItem(rules, "pack_basic")};
    const PW::Item pouch{static_cast<std::uint32_t>(rules.items.size() - 1)};
    const PW::Item nails{*PW::FindItem(rules, "nail_ammo")};
    // The pack holds nails in its slot 1 and pouches in its slots 2 and 4, read in another order (the slot 4 pouch first);
    // each pouch holds nails.
    PW::ItemTree tree(rules, 1, rules.characters.Player().equipmentSlots, 0,
                      {{10, kBackpack, pack, std::nullopt, 1}, {11, 4, pouch, std::nullopt, 10}, {12, 1, nails, 30, 11}, {13, 1, nails, 5, 10},
                       {15, 2, pouch, std::nullopt, 10}, {16, 1, nails, 9, 15}});
    PW::ItemTree other(rules, 2, rules.characters.Player().equipmentSlots, 0, {{20, kBackpack, pack, std::nullopt, 2}, {21, 2, pouch, std::nullopt, 20}, {22, 1, nails, 7, 21}});
    // The same tree read anew from what it holds now: its answers are the ones the changes kept.
    const auto same = [&](const PW::ItemTree& changed, const char* what) {
        const PW::ItemTree anew(rules, changed.Root(), rules.characters.Player().equipmentSlots, 0, changed.Entries());
        INFO(what);
        CHECK_MESSAGE(IdsOf(changed.InPlaceOrder()) == IdsOf(anew.InPlaceOrder()), "[tree-index] the items in the places' order");
        CHECK_MESSAGE(changed.Places().size() == anew.Places().size(), "[tree-index] the places");
        for (const PW::HeldEntry& entry : changed.Entries()) {
            CHECK_MESSAGE(changed.In(entry.in, entry.slot) == changed.Find(entry.id), "[tree-index] each item in its holder's slot");
            CHECK_MESSAGE(changed.HeightOf(entry.id) == anew.HeightOf(entry.id), "[tree-index] each item's height");
            CHECK(changed.DepthOf(entry.in) == anew.DepthOf(entry.in));
        }
        CHECK(changed.HeightOf(changed.Root()) == anew.HeightOf(anew.Root()));
    };
    REQUIRE_MESSAGE((IdsOf(tree.InPlaceOrder()) == std::vector<K::EntityId>{10, 13, 15, 11, 16, 12}), "[tree-index] by slot, not as read");
    tree.Move(13, 11, 2);
    CHECK_MESSAGE((tree.In(10, 1) == nullptr && tree.In(11, 2) == tree.Find(13)), "[tree-index] a move leaves its slot and takes the other");
    same(tree, "Move");
    tree.SetCount(12, 29);
    CHECK(tree.Find(12)->count == 29U);
    tree.Add(PW::HeldEntry{14, 1, nails, 1, 10});
    CHECK_MESSAGE(tree.In(10, 1) == tree.Find(14), "[tree-index] an added item in its slot");
    same(tree, "Add");
    other.Graft(tree.Take(11), 20, 3);
    CHECK_MESSAGE((tree.Find(11) == nullptr && tree.Find(13) == nullptr && tree.HeightOf(10) == 3), "[tree-index] what is taken leaves the indexes");
    CHECK_MESSAGE((other.In(20, 3) == other.Find(11) && other.In(11, 2) == other.Find(13) && other.HeightOf(20) == 3), "[tree-index] what is grafted joins them");
    same(tree, "Take");
    same(other, "Graft");
}
