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
    REQUIRE(places.size() == rules.slots.size() + 6 + 1);
    CHECK((places[kBackpack - 1].holder == player && places[kBackpack - 1].depth == 0));
    CHECK((places[rules.slots.size()].holder == pack && places[rules.slots.size()].depth == 1));
    CHECK_MESSAGE((places.back().holder == inner && places.back().depth == 2), "[tree-places] a holder's places at the holder's depth");
    CHECK((IdsOf(tree.InPlaceOrder()) == std::vector<K::EntityId>{pack, inner, nails}));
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
    PW::ItemTree from(rules, 1, rules.slots, 0, {{10, kBackpack, pack, std::nullopt, 1}, {11, 2, pouch, std::nullopt, 10}, {12, 1, nails, 30, 11}});
    PW::ItemTree into(rules, 2, rules.slots, 0, {{20, kBackpack, pack, std::nullopt, 2}});
    std::vector<PW::HeldEntry> moved = from.Take(11);
    REQUIRE(moved.size() == 2);
    CHECK_MESSAGE(moved.front().id == 11, "[tree-take] the item first");
    CHECK((from.Find(11) == nullptr && from.Find(12) == nullptr && from.HeightOf(10) == 1));
    into.Graft(std::move(moved), 20, 3);
    REQUIRE_MESSAGE((into.Find(11)->in == 20 && into.Find(11)->slot == 3), "[tree-graft] the top item takes the holder and slot");
    CHECK_MESSAGE((into.Find(12)->in == 11 && into.Find(12)->slot == 1), "[tree-graft] what is inside it is as it was");
    CHECK((into.DepthOf(11) == 2 && into.HeightOf(20) == 3 && into.HeightOf(2) == 4));
}
