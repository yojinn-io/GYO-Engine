// The item rules as pure plans (world/ItemPlans.hpp), without a World: CheckPlace, PlanMove on the trees a request
// reaches. Carrying the effects out is the step's (ItemStepTests).

#include <doctest/doctest.h>

#include "ItemTestSupport.hpp"
#include "PickupPlanSupport.hpp"

#include "object_fps_pvp/world/ItemPlans.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

// The shipped rules with a pouch (a container that goes in a pack slot and has one pack slot); a wearer's tree and the
// tree of a pack lying on the ground it searches.
struct Plans {
    PW::GameRules rules = MatchRules(*ShippedContent());
    PW::Item pack;
    PW::Item pouch;
    PW::Item nails;
    static constexpr K::EntityId kWearer = 1;
    static constexpr K::EntityId kLying = 50;
    PW::Revealed revealed;

    Plans() {
        sim::ItemDefinition definition = rules.items[*PW::FindItem(rules, "pack_basic")];
        definition.id = "pouch";
        definition.slots = {"pack"};
        definition.container = {sim::EquipmentSlot{"p1", "pack"}};
        rules.items.push_back(definition);
        pack = PW::Item{*PW::FindItem(rules, "pack_basic")};
        pouch = PW::Item{static_cast<std::uint32_t>(rules.items.size() - 1)};
        nails = PW::Item{*PW::FindItem(rules, "nail_ammo")};
        revealed.Add(kLying, 51);
    }
    // The wearer: a pack on its back; 50 nails in the first pocket; in the pack, 30 nails (slot 1) and a pouch (slot 2)
    // with a pouch inside it.
    PW::ItemTree Own(const std::uint32_t pocketCount = 50) const {
        return PW::ItemTree(rules, kWearer, rules.characters.Player().equipmentSlots, 0,
                            {{10, kBackpack, pack, std::nullopt, kWearer},
                             {11, kPocket1, nails, pocketCount, kWearer},
                             {12, 1, nails, 30, 10},
                             {14, 2, pouch, std::nullopt, 10},
                             {15, 1, pouch, std::nullopt, 14}});
    }
    // The pack on the ground: 20 nails revealed to the wearer (slot 1), 10 not (slot 2).
    PW::ItemTree Lying() const {
        return PW::ItemTree(rules, kLying, rules.items[pack.definition].container, 1,
                            {{51, 1, nails, 20, kLying}, {52, 2, nails, 10, kLying}});
    }
    PW::MoveDecision Decide(const PW::ItemTree& own, const PW::ItemTree* searched, const PW::ItemOp& op) const {
        std::optional<PW::SearchedReach> reach;
        if (searched != nullptr) reach.emplace(*searched, revealed);
        return PW::PlanMove(PW::MoveReach{own, reach}, op);
    }
    std::optional<PW::ItemRefusal> Refused(const PW::ItemTree& own, const PW::ItemTree* searched, const PW::ItemOp& op) const {
        const PW::MoveDecision decision = Decide(own, searched, op);
        if (const PW::ItemRefusal* refused = std::get_if<PW::ItemRefusal>(&decision)) return *refused;
        return std::nullopt;
    }
    // The plan of a request that is not refused (REQUIRE: it is one).
    PW::MovePlan Plan(const PW::ItemTree& own, const PW::ItemTree* searched, const PW::ItemOp& op) const {
        const PW::MoveDecision decision = Decide(own, searched, op);
        REQUIRE_MESSAGE(std::holds_alternative<PW::MovePlan>(decision), "[plan] a plan, not a refusal");
        return std::get<PW::MovePlan>(decision);
    }
};

} // namespace

TEST_CASE("world: item plans: PlanMove refuses in ItemRefusal's order, from what the trees say") {
    const Plans p;
    const PW::ItemTree own = p.Own();
    const PW::ItemTree lying = p.Lying();
    CHECK_MESSAGE(std::holds_alternative<PW::NotHeld>(p.Decide(own, &lying, Move(999, Plans::kWearer, kPocket1 + 1))), "[plan-not-held] in no tree reached");
    const auto refusal = [&](const PW::ItemOp& op) { return p.Refused(own, &lying, op); };
    CHECK_MESSAGE(refusal(Move(11, 999, 1)) == PW::ItemRefusal::OutOfReach, "[plan-out-of-reach] a holder in no tree reached");
    CHECK_MESSAGE(refusal(Move(52, Plans::kWearer, kPocket1 + 1)) == PW::ItemRefusal::NotRevealed, "[plan-not-revealed] an item not revealed");
    CHECK(refusal(Drop(52)) == PW::ItemRefusal::NotRevealed);
    CHECK_MESSAGE(refusal(Move(11, Plans::kLying, 2)) == PW::ItemRefusal::NotRevealed, "[plan-not-revealed] onto an item not revealed");
    CHECK_MESSAGE(refusal(Move(11, Plans::kWearer, 99)) == PW::ItemRefusal::NoSuchSlot, "[plan-no-such-slot]");
    CHECK_MESSAGE(refusal(Move(11, Plans::kWearer, kBackpack)) == PW::ItemRefusal::WrongKind, "[plan-wrong-kind] nails on the back");
    CHECK_MESSAGE(refusal(Move(10, Plans::kWearer, kPrimary)) == PW::ItemRefusal::WrongKind, "[plan-wrong-kind] a pack in the hand");
    CHECK_MESSAGE(refusal(Move(14, 14, 1)) == PW::ItemRefusal::Cycle, "[plan-cycle] into itself");
    CHECK_MESSAGE(refusal(Move(14, 15, 1)) == PW::ItemRefusal::Cycle, "[plan-cycle] into what is inside it");
    CHECK_MESSAGE(refusal(Split(11, Plans::kWearer, kPocket1 + 1, 0)) == PW::ItemRefusal::BadCount, "[plan-bad-count] none");
    CHECK(refusal(Split(11, Plans::kWearer, kPocket1 + 1, 50)) == PW::ItemRefusal::BadCount);
    CHECK(refusal(Split(14, 10, 3, 1)) == PW::ItemRefusal::BadCount);
    CHECK_MESSAGE(refusal(Move(11, 10, 2)) == PW::ItemRefusal::SlotTaken, "[plan-slot-taken] another item, which does not go in a pocket");
    CHECK_MESSAGE(refusal(Move(15, 10, 2)) == PW::ItemRefusal::SlotTaken, "[plan-slot-taken] the pouch it is in does not go into itself");
    CHECK_MESSAGE(refusal(Split(11, Plans::kWearer, kPocket1, 5)) == PW::ItemRefusal::SlotTaken, "[plan-slot-taken] a split onto itself");
    const PW::ItemTree full = p.Own(60);
    CHECK_MESSAGE(p.Refused(full, nullptr, Split(12, Plans::kWearer, kPocket1, 5)) == PW::ItemRefusal::SlotTaken,
                  "[plan-slot-taken] a full stack takes none, and a split changes no places");
    // Searching nothing: the pack on the ground is out of reach.
    CHECK(std::holds_alternative<PW::NotHeld>(p.Decide(own, nullptr, Move(51, Plans::kWearer, kPocket1 + 1))));
    CHECK(p.Refused(own, nullptr, Move(11, Plans::kLying, 3)) == PW::ItemRefusal::OutOfReach);
}

// The user's rules of 2026-12-24: a pack goes into a pocket with what is in it, and into no pack.
TEST_CASE("world: item plans: a pack leaves the back with what is in it, into a pocket, never into a pack; one not worn takes what is put into it by name alone; a container that is not worn at all holds items anywhere") {
    const Plans p;
    const PW::ItemTree full = p.Own();
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(full, nullptr, Move(10, Plans::kWearer, kPocket1 + 1)))), "[pvp-pack-full-pocket] into a pocket");
    CHECK_MESSAGE(p.Refused(full, nullptr, Move(10, Plans::kWearer, kPocket1)) == PW::ItemRefusal::SlotTaken, "nails are not worn in its place");
    CHECK_MESSAGE(p.Refused(full, nullptr, Move(14, Plans::kWearer, kBackpack)) == PW::ItemRefusal::WrongKind, "a pouch is not worn");
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(full, nullptr, Move(14, 10, 5)))), "a pouch goes with what is in it");
    // A spare pack in the pocket, the one worn full or empty: they change places, whichever is moved.
    const auto wearing = [&](const bool nails, const K::EntityId in, const std::uint32_t slot) {
        std::vector<PW::HeldEntry> held{{10, kBackpack, p.pack, std::nullopt, Plans::kWearer}, {20, slot, p.pack, std::nullopt, in}};
        if (nails) held.push_back({21, 9, p.nails, 5, 10});
        return PW::ItemTree(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, held);
    };
    const PW::ItemTree spare = wearing(true, Plans::kWearer, kPocket1);
    for (const PW::ItemOp& op : {Move(20, Plans::kWearer, kBackpack), Move(10, Plans::kWearer, kPocket1)}) {
        CHECK_MESSAGE(std::holds_alternative<PW::SwapItems>(Only(p.Plan(spare, nullptr, op))), "[pvp-pack-full-pocket] the one worn, full, changed for it: " << op.item);
    }
    CHECK_MESSAGE(p.Refused(wearing(false, 10, 2), nullptr, Move(20, Plans::kWearer, kBackpack)) == PW::ItemRefusal::SlotTaken, "[pvp-pack-not-nested] the one worn does not go where the spare is");
    CHECK_MESSAGE(std::holds_alternative<PW::SwapItems>(Only(p.Plan(wearing(false, Plans::kWearer, kPocket1), nullptr, Move(20, Plans::kWearer, kBackpack)))),
                  "[pvp-pack-pocket] both empty: they change places");
    // Into no pack, empty or not: the one worn, itself, one on the ground; one there already comes out, and not back in.
    CHECK_MESSAGE(p.Refused(spare, nullptr, Move(20, 10, 3)) == PW::ItemRefusal::WrongKind, "[pvp-pack-not-nested] into the one worn");
    CHECK_MESSAGE(p.Refused(full, nullptr, Move(10, 10, 3)) == PW::ItemRefusal::WrongKind, "[pvp-pack-not-nested] into itself");
    const PW::ItemTree bag(p.rules, Plans::kLying, p.rules.items[p.pack.definition].container, 1, {});
    CHECK_MESSAGE(p.Refused(spare, &bag, Move(20, Plans::kLying, 1)) == PW::ItemRefusal::WrongKind, "[pvp-pack-not-nested] into one on the ground");
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(wearing(false, 10, 2), nullptr, Move(20, Plans::kWearer, kPocket1)))), "[pvp-pack-not-nested] out");
    CHECK_MESSAGE(p.Refused(wearing(false, 10, 2), nullptr, Move(20, 10, 3)) == PW::ItemRefusal::WrongKind, "[pvp-pack-not-nested] nor to another slot of it");
    // Not worn: what is put into it by name goes in, and comes out; nothing else finds its slots.
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(spare, nullptr, Move(21, 20, 1)))), "[pvp-pack-by-name] into one in a pocket");
    CHECK_MESSAGE(p.Refused(spare, nullptr, Move(21, 20, 19)) == PW::ItemRefusal::NoSuchSlot, "[pvp-pack-by-name] eighteen slots, no more");
    CHECK_MESSAGE((spare.AllSlotsOf(20).size() == 18U && spare.AllSlotsOf(21).empty() && spare.AllSlotsOf(999).empty()), "[pvp-pack-by-name]");
    CHECK_MESSAGE((spare.SlotsOf(20).empty() && spare.SlotsOf(10).size() == 18U), "[pvp-pack-closed]");
    CHECK_MESSAGE(spare.Places().size() == p.rules.characters.Player().equipmentSlots.size() + 18U, "[pvp-pack-closed] none of its slots is a place");
    CHECK_MESSAGE(wearing(false, 10, 2).SlotsOf(20).empty(), "[pvp-pack-closed] one in another already (a save of before)");
    const PW::ItemTree shut(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, {{10, kPocket1, p.pack, std::nullopt, Plans::kWearer}, {14, 2, p.pouch, std::nullopt, 10}});
    CHECK_MESSAGE((shut.SlotsOf(14).empty() && full.SlotsOf(14).size() == 1U), "[pvp-pack-closed] nor what is in one, a container too");
    CHECK_MESSAGE(bag.SlotsOf(Plans::kLying).size() == 18U, "[pvp-pack-closed] on the ground it holds items");
    // An item the rules do not know (a save's), and a holder that is not in the tree.
    const PW::ItemTree odd(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, {{30, kPocket1, PW::Item{static_cast<std::uint32_t>(p.rules.items.size())}, std::nullopt, Plans::kWearer}});
    CHECK_MESSAGE((odd.SlotsOf(30).empty() && odd.SlotsOf(31).empty()), "[pvp-pack-closed] nor has an unknown item, or none, slots");
}

// The user's answers of 2026-12-23 (pvp-pack-rules declaration 6 and 8): a pack leaves the back whole for the ground or for
// a corpse's back, and comes from one; one's own is put down first.
TEST_CASE("world: item plans: the pack worn goes to the ground, and from back to back where none is worn, with what is in it; between two holders what is worn is never changed") {
    const Plans p;
    const PW::ItemTree own = p.Own();
    CHECK_MESSAGE(std::holds_alternative<PW::DetachItem>(Only(p.Plan(own, nullptr, Drop(10)))), "[pvp-pack-whole] dropped");
    const auto wearer = [&](const std::vector<PW::HeldEntry>& held) { return PW::ItemTree(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, held); };
    const auto corpse = [&](const std::vector<PW::HeldEntry>& held) { return PW::ItemTree(p.rules, Plans::kLying, p.rules.characters.Player().equipmentSlots, 0, held); };
    const PW::HeldEntry theirs{51, kBackpack, p.pack, std::nullopt, Plans::kLying};
    const PW::ItemTree full = corpse({theirs, {52, 1, p.nails, 10, 51}});
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(wearer({}), &full, Move(51, Plans::kWearer, kBackpack)))), "[pvp-pack-whole] the corpse's put on");
    const PW::ItemTree bare = corpse({});
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(own, &bare, Move(10, Plans::kLying, kBackpack)))), "[pvp-pack-whole] the player's put on it");
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(own, &full, Move(51, Plans::kWearer, kPocket1 + 1)))), "[pvp-pack-full-pocket] the corpse's into a pocket, one's own worn");
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(own, &full, Move(51, Plans::kLying, kPocket1 + 1)))), "[pvp-pack-full-pocket] into one of its own");
    // Both worn: neither way, whatever is in them.
    const PW::ItemTree empty = corpse({theirs});
    const PW::ItemTree emptyOwn = wearer({{10, kBackpack, p.pack, std::nullopt, Plans::kWearer}, {20, kPocket1, p.pack, std::nullopt, Plans::kWearer}});
    for (const auto& [mine, other] : {std::pair{&own, &full}, std::pair{&emptyOwn, &empty}}) {
        CHECK_MESSAGE(p.Refused(*mine, other, Move(51, Plans::kWearer, kBackpack)) == PW::ItemRefusal::SlotTaken, "[pvp-worn-not-changed] the corpse's dragged");
        CHECK_MESSAGE(p.Refused(*mine, other, Move(10, Plans::kLying, kBackpack)) == PW::ItemRefusal::SlotTaken, "[pvp-worn-not-changed] one's own dragged");
    }
    // One worn, the other in a pocket or a chest: neither way, from either end.
    CHECK_MESSAGE(p.Refused(emptyOwn, &empty, Move(51, Plans::kWearer, kPocket1)) == PW::ItemRefusal::SlotTaken, "[pvp-worn-not-changed] worn there");
    CHECK_MESSAGE(p.Refused(emptyOwn, &empty, Move(20, Plans::kLying, kBackpack)) == PW::ItemRefusal::SlotTaken, "[pvp-worn-not-changed] into theirs");
    const std::vector<sim::EquipmentSlot> slots{{"chest_1", "pocket"}};  // of a kind a pack goes in
    const PW::ItemTree chest(p.rules, Plans::kLying, slots, 0, {{51, 1, p.pack, std::nullopt, Plans::kLying}});
    CHECK_MESSAGE(p.Refused(emptyOwn, &chest, Move(51, Plans::kWearer, kBackpack)) == PW::ItemRefusal::SlotTaken, "[pvp-worn-not-changed] a chest's");
    CHECK_MESSAGE(p.Refused(emptyOwn, &chest, Move(10, Plans::kLying, 1)) == PW::ItemRefusal::SlotTaken, "[pvp-worn-not-changed] onto a chest's");
    const PW::ItemTree carrying = wearer({{20, kPocket1, p.pack, std::nullopt, Plans::kWearer}, {21, 1, p.nails, 5, 20}});
    CHECK_MESSAGE(std::holds_alternative<PW::SwapItems>(Only(p.Plan(carrying, &chest, Move(51, Plans::kWearer, kPocket1)))), "[pvp-chest-pack-full] a pocket's, not empty, changed for a chest's");
    const PW::ItemTree bareChest(p.rules, Plans::kLying, slots, 0, {});
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(own, &bareChest, Move(10, Plans::kLying, 1)))), "[pvp-chest-pack-full] the one worn, not empty, into a chest");
    // What neither wears changes places as before.
    CHECK_MESSAGE(std::holds_alternative<PW::SwapItems>(Only(p.Plan(emptyOwn, &chest, Move(51, Plans::kWearer, kPocket1)))), "[pvp-worn-not-changed] a pocket's and a chest's");
}

TEST_CASE("world: item plans: a pack picked up is worn when none is; else it goes into the pockets alone, with items in it or not") {
    const Plans p;
    std::vector<PW::HeldEntry> held;
    const auto taken = [&](const std::uint32_t height) {
        return PW::PlanPickup(PW::ItemTree(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, held), 900, p.pack, std::nullopt, height);
    };
    CHECK_MESSAGE((Spread(taken(1)).into == Plans::kWearer && Spread(taken(1)).slot == kBackpack), "[pvp-pack-worn-first] though the pockets come before");
    CHECK_MESSAGE(Spread(taken(2)).slot == kBackpack, "[pvp-pack-worn-first] with what is in it");
    held.push_back({10, kBackpack, p.pack, std::nullopt, Plans::kWearer});
    CHECK_MESSAGE((Spread(taken(1)).into == Plans::kWearer && Spread(taken(1)).slot == kPocket1), "[pvp-pack-worn-first] one worn: the first pocket");
    CHECK_MESSAGE((Spread(taken(2)).into == Plans::kWearer && Spread(taken(2)).slot == kPocket1), "[pvp-pack-full-pocket] one worn, this one full");
    for (const std::uint32_t slot : {kPocket1, kPocket1 + 1, kPocket1 + 2, kPocket1 + 3, kBackpack + 1, kBackpack + 2}) held.push_back({20 + slot, slot, p.nails, 60, Plans::kWearer});
    for (const std::uint32_t height : {1U, 2U}) CHECK_MESSAGE(taken(height).refused == PW::PickupRefusal::NoSlot, "[pvp-pack-not-nested] the pockets full: not into the pack");
}

TEST_CASE("world: item plans: TooDeep counts the item's whole tree from the holder's depth") {
    const Plans p;
    std::vector<PW::HeldEntry> held{{100, kBackpack, p.pack, std::nullopt, Plans::kWearer}};
    for (K::EntityId id = 101; id <= 106; ++id) held.push_back({id, 1, p.pouch, std::nullopt, id - 1});
    held.push_back({200, 2, p.pouch, std::nullopt, 100});
    held.push_back({201, 1, p.pouch, std::nullopt, 200});
    held.push_back({202, 3, p.pouch, std::nullopt, 100});
    const PW::ItemTree tree(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, held);
    REQUIRE(tree.DepthOf(106) == 7);
    CHECK_MESSAGE(p.Refused(tree, nullptr, Move(200, 106, 1)) == PW::ItemRefusal::TooDeep, "[plan-too-deep] 7 + 2 > 8");
    const PW::MoveDecision fits = p.Decide(tree, nullptr, Move(202, 106, 1));
    CHECK_MESSAGE((std::holds_alternative<PW::MovePlan>(fits) && std::holds_alternative<PW::PlaceItem>(Only(std::get<PW::MovePlan>(fits)))),
                  "[plan-too-deep] 7 + 1 fits");
    CHECK_MESSAGE(p.Refused(tree, nullptr, Move(101, 106, 1)) == PW::ItemRefusal::Cycle, "[check-place-order] a cycle before too deep");
    // One at the deepest: nothing goes into it, so it has no places.
    std::vector<PW::HeldEntry> deepest = held;
    deepest.push_back({107, 1, p.pouch, std::nullopt, 106});
    const std::vector<PW::HeldPlace> places = PW::ItemTree(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, deepest).Places();
    CHECK_MESSAGE((std::ranges::count(places, K::EntityId{106}, &PW::HeldPlace::holder) == 1 && std::ranges::count(places, K::EntityId{107}, &PW::HeldPlace::holder) == 0),
                  "[plan-too-deep] places down to depth 7");
    // The one there would go too deep where the item was, though the item fits: they do not change places.
    held.push_back({107, 1, p.nails, 5, 106});
    const PW::ItemTree full(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, held);
    CHECK_MESSAGE(p.Refused(full, nullptr, Move(107, 100, 2)) == PW::ItemRefusal::SlotTaken, "[plan-slot-taken] 7 + 2 > 8");
}

TEST_CASE("world: item plans: PlanMove's effects") {
    const Plans p;
    SUBCASE("a move into a free slot; onto its own slot: nothing") {
        PW::ItemTree own = p.Own();
        const PW::MovePlan plan = p.Plan(own, nullptr, Move(11, Plans::kWearer, kPocket1 + 1));
        const PW::PlaceItem* place = std::get_if<PW::PlaceItem>(&Only(plan));
        REQUIRE_MESSAGE(place != nullptr, "[plan-place]");
        CHECK((place->item == 11 && place->holder == Plans::kWearer && place->slot == kPocket1 + 1));
        own.Move(11, Plans::kWearer, kPocket1 + 1);
        const PW::MovePlan stay = p.Plan(own, nullptr, Move(11, Plans::kWearer, kPocket1 + 1));
        CHECK_MESSAGE(stay.effects.empty(), "[plan-place] already there");
    }
    SUBCASE("a merge, a merge that empties the stack, a split onto a stack") {
        PW::ItemTree own = p.Own();
        PW::MovePlan plan = p.Plan(own, nullptr, Move(12, Plans::kWearer, kPocket1));
        const PW::MoveCount* count = std::get_if<PW::MoveCount>(&Only(plan));
        REQUIRE_MESSAGE(count != nullptr, "[plan-merge]");
        CHECK_MESSAGE((count->from == 12 && count->onto == 11 && count->count == 10 && plan.left == 20), "[plan-merge] up to the item's stack");
        PW::ItemTree some = p.Own(20);
        plan = p.Plan(some, nullptr, Move(12, Plans::kWearer, kPocket1));
        CHECK((std::get<PW::MoveCount>(Only(plan)).count == 30 && plan.left == 0));
        PW::ItemTree split = p.Own();
        plan = p.Plan(split, nullptr, Split(12, Plans::kWearer, kPocket1, 25));
        CHECK_MESSAGE((std::get<PW::MoveCount>(Only(plan)).count == 10 && plan.left == 15), "[plan-split-merge] what fits");
    }
    SUBCASE("onto an item it adds nothing to, each going where the other was: they change places") {
        const auto swapped = [&](const PW::ItemTree& own, const PW::ItemTree* searched, const PW::ItemOp& op) {
            const PW::MovePlan plan = p.Plan(own, searched, op);
            const PW::SwapItems* swap = std::get_if<PW::SwapItems>(&Only(plan));
            REQUIRE_MESSAGE(swap != nullptr, "[plan-swap]");
            CHECK_MESSAGE(swap->item == op.item, "[plan-swap]");
            return swap->with;
        };
        CHECK_MESSAGE(swapped(p.Own(60), nullptr, Move(12, Plans::kWearer, kPocket1)) == 11U, "[plan-swap] stacks of the same item, the one there full");
        CHECK_MESSAGE(swapped(p.Own(), nullptr, Move(12, 14, 1)) == 15U, "[plan-swap] another item, one container down");
        const PW::ItemTree lying = p.Lying();
        CHECK_MESSAGE(swapped(p.Own(), &lying, Move(14, Plans::kLying, 1)) == 51U, "[plan-swap] with the holder searched");
    }
    SUBCASE("a split into a free slot makes a stack; a drop detaches the item") {
        PW::ItemTree own = p.Own();
        PW::MovePlan plan = p.Plan(own, nullptr, Split(11, Plans::kWearer, kPocket1 + 1, 5));
        const PW::SplitNew* made = std::get_if<PW::SplitNew>(&Only(plan));
        REQUIRE_MESSAGE(made != nullptr, "[plan-split-new]");
        CHECK((made->from == 11 && made->holder == Plans::kWearer && made->slot == kPocket1 + 1 && made->count == 5));
        plan = p.Plan(own, nullptr, Drop(10));
        REQUIRE_MESSAGE(std::holds_alternative<PW::DetachItem>(Only(plan)), "[plan-drop]");
    }
    SUBCASE("between the wearer's tree and the searched one: from one, into the other") {
        PW::ItemTree own = p.Own();
        PW::ItemTree lying = p.Lying();
        PW::MovePlan plan = p.Plan(own, &lying, Move(51, Plans::kWearer, kPocket1 + 1));
        REQUIRE(std::holds_alternative<PW::PlaceItem>(Only(plan)));
        CHECK_MESSAGE((plan.from == PW::Reached::Searched && plan.into == PW::Reached::Own), "[plan-searched] from the searched tree");
        plan = p.Plan(own, &lying, Move(14, Plans::kLying, 3));
        CHECK_MESSAGE((plan.from == PW::Reached::Own && plan.into == PW::Reached::Searched), "[plan-searched] into the searched tree");
    }
}

// A Stow names the container alone; which of its slots, the plan finds.
TEST_CASE("world: item plans: a stow fills the stacks of its kind in the container, then its first free slot; what does not fit stays; what the actor does not know there is passed over untold") {
    const Plans p;
    const auto wearer = [&](std::vector<PW::HeldEntry> held) {
        held.push_back({20, kPocket1 + 1, p.pack, std::nullopt, Plans::kWearer});
        return PW::ItemTree(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, held);
    };
    const PW::HeldEntry fifty{11, kPocket1, p.nails, 50, Plans::kWearer};
    const auto counts = [](const PW::MovePlan& plan) {
        std::vector<std::pair<K::EntityId, std::uint32_t>> onto;
        for (const PW::MoveEffect& effect : plan.effects) {
            if (const PW::MoveCount* count = std::get_if<PW::MoveCount>(&effect)) onto.emplace_back(count->onto, count->count);
        }
        return onto;
    };
    using Onto = std::vector<std::pair<K::EntityId, std::uint32_t>>;
    SUBCASE("onto its stacks by slot, then what is left into the first free slot") {
        const PW::ItemTree own = wearer({fifty, {21, 4, p.nails, 50, 20}, {22, 2, p.nails, 45, 20}, {23, 1, p.nails, 60, 20}});
        PW::MovePlan plan = p.Plan(own, nullptr, Stow(11, 20));
        CHECK_MESSAGE(counts(plan) == (Onto{{22, 15}, {21, 10}}), "[pvp-stow-stacks-first]");
        const PW::PlaceItem* place = std::get_if<PW::PlaceItem>(&plan.effects.back());
        REQUIRE_MESSAGE((plan.effects.size() == 3U && place != nullptr), "[pvp-stow-free-slot]");
        CHECK_MESSAGE((place->item == 11 && place->holder == 20 && place->slot == 3 && plan.left == 0), "[pvp-stow-free-slot] the first free one");
        // Some of a stack: the count asked alone, the rest of it a stack of its own; all of it merged, none.
        plan = p.Plan(own, nullptr, Stow(11, 20, 30));
        const PW::SplitNew* made = std::get_if<PW::SplitNew>(&plan.effects.back());
        REQUIRE_MESSAGE((counts(plan) == (Onto{{22, 15}, {21, 10}}) && made != nullptr), "[pvp-stow-count]");
        CHECK_MESSAGE((made->from == 11 && made->holder == 20 && made->slot == 3 && made->count == 5 && plan.left == 0), "[pvp-stow-count] what is left of the count");
        plan = p.Plan(own, nullptr, Stow(11, 20, 15));
        CHECK_MESSAGE((plan.effects.size() == 1U && counts(plan) == (Onto{{22, 15}}) && plan.left == 0), "[pvp-stow-count] merged, whole");
        for (const std::uint32_t count : {50U, 51U, 0xFFFFFFFFU}) CHECK_MESSAGE(p.Refused(own, nullptr, Stow(11, 20, count)) == PW::ItemRefusal::BadCount, "[pvp-stow-count] not less than all of it");
        CHECK_MESSAGE(p.Plan(own, nullptr, Stow(21, 20)).effects.empty(), "[pvp-stow-inside] in it already: nothing");
        CHECK_MESSAGE(p.Refused(own, nullptr, Stow(21, 20, 50)) == PW::ItemRefusal::BadCount, "[pvp-stow-inside] the count is checked there too");
        // A slot named, there or not: as any other field an operation does not use.
        PW::ItemOp named = Stow(11, 20);
        named.slot = 0xFFFFFFFFU;
        plan = p.Plan(own, nullptr, named);
        place = std::get_if<PW::PlaceItem>(&plan.effects.back());
        CHECK_MESSAGE((place != nullptr && place->slot == 3), "[pvp-stow-slot] the authority chooses");
    }
    SUBCASE("no room for all of it: what does not fit stays; for none of it: refused") {
        std::vector<PW::HeldEntry> held{fifty};
        for (std::uint32_t slot = 1; slot <= 18; ++slot) held.push_back({100 + slot, slot, p.nails, slot == 7 ? 40U : 60U, 20});
        const PW::MovePlan plan = p.Plan(wearer(held), nullptr, Stow(11, 20));
        CHECK_MESSAGE((counts(plan) == (Onto{{107, 20}}) && plan.effects.size() == 1U && plan.left == 30), "[pvp-stow-left]");
        const PW::MovePlan some = p.Plan(wearer(held), nullptr, Stow(11, 20, 30));
        CHECK_MESSAGE((counts(some) == (Onto{{107, 20}}) && some.effects.size() == 1U && some.left == 10), "[pvp-stow-left] of the count asked");
        held[7].count = 60;
        CHECK_MESSAGE(p.Refused(wearer(held), nullptr, Stow(11, 20)) == PW::ItemRefusal::SlotTaken, "[pvp-stow-full]");
    }
    SUBCASE("only into a container the tree carries, by its slots' kinds, and into no container inside the item") {
        const PW::ItemTree own = p.Own();
        CHECK_MESSAGE(p.Refused(own, nullptr, Stow(11, Plans::kWearer)) == PW::ItemRefusal::NoSuchSlot, "[pvp-stow-root] the player itself");
        CHECK_MESSAGE(p.Refused(own, nullptr, Stow(12, 11)) == PW::ItemRefusal::NoSuchSlot, "[pvp-stow-root] no container");
        for (const K::EntityId none : {K::EntityId{0}, K::EntityId{999}}) CHECK_MESSAGE(p.Refused(own, nullptr, Stow(11, none)) == PW::ItemRefusal::OutOfReach, "[pvp-stow-root] in no tree reached");
        CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(p.Plan(own, nullptr, Stow(11, 10)).effects.back()), "[pvp-stow-worn] into the one worn as well");
        const PW::ItemTree two = wearer({{10, kBackpack, p.pack, std::nullopt, Plans::kWearer}});
        for (const auto& [item, into] : {std::pair{20, 10}, std::pair{10, 20}, std::pair{20, 20}}) {
            CHECK_MESSAGE(p.Refused(two, nullptr, Stow(static_cast<K::EntityId>(item), static_cast<K::EntityId>(into))) == PW::ItemRefusal::WrongKind, "[pvp-pack-not-nested] a pack into a pack");
        }
        CHECK_MESSAGE(p.Refused(own, nullptr, Stow(14, 15)) == PW::ItemRefusal::Cycle, "[pvp-stow-cycle]");
        CHECK_MESSAGE(p.Refused(two, nullptr, Stow(20, 10, 1)) == PW::ItemRefusal::BadCount, "[pvp-stow-count] of what is no stack");
    }
    SUBCASE("into the pack of a holder searched") {
        // 53 is a pack in the holder's pocket; in it 10 nails not revealed (slot 1) and 20 revealed (slot 3).
        const PW::ItemTree corpse(p.rules, Plans::kLying, p.rules.characters.Player().equipmentSlots, 0,
                                  {{53, kPocket1, p.pack, std::nullopt, Plans::kLying}, {54, 1, p.nails, 10, 53}, {55, 3, p.nails, 20, 53}});
        const PW::ItemTree own = wearer({fifty});
        CHECK_MESSAGE(p.Refused(own, &corpse, Stow(11, 53)) == PW::ItemRefusal::NotRevealed, "[pvp-stow-hidden] the pack not revealed");
        CHECK_MESSAGE(p.Refused(own, &corpse, Stow(11, Plans::kLying)) == PW::ItemRefusal::NoSuchSlot, "[pvp-stow-root] the holder searched itself");
        Plans known;
        known.revealed.Add(Plans::kLying, 53);
        known.revealed.Add(Plans::kLying, 55);
        const PW::MovePlan plan = known.Plan(own, &corpse, Stow(11, 53));
        CHECK_MESSAGE(counts(plan) == (Onto{{55, 40}}), "[pvp-stow-hidden] onto the stack it knows alone");
        const PW::PlaceItem* place = std::get_if<PW::PlaceItem>(&plan.effects.back());
        REQUIRE(place != nullptr);
        CHECK_MESSAGE((place->slot == 2 && plan.into == PW::Reached::Searched), "[pvp-stow-hidden] nor over the one it does not");
        std::vector<PW::HeldEntry> full{{53, kPocket1, p.pack, std::nullopt, Plans::kLying}};
        for (std::uint32_t slot = 1; slot <= 18; ++slot) full.push_back({100 + slot, slot, p.nails, 10, 53});
        const PW::ItemTree hidden(p.rules, Plans::kLying, p.rules.characters.Player().equipmentSlots, 0, full);
        CHECK_MESSAGE(known.Refused(own, &hidden, Stow(11, 53)) == PW::ItemRefusal::SlotTaken, "[pvp-stow-hidden] full of what it does not know: full, no more told");
    }
}

TEST_CASE("world: item plans: CheckPlace gives PlanPickup and PlanMove the same answer for the same place") {
    const Plans p;
    const PW::ItemTree own = p.Own();
    // A pouch: the character's slots are of other kinds; the pack's slot 1 and 2 are taken; its slot 3 is free.
    const PW::Placing pouch{p.pouch, std::nullopt, 1};
    CHECK_MESSAGE(PW::CheckPlace(own, pouch, Plans::kWearer, kPrimary) == PW::PlaceProblem::WrongKind, "[check-place]");
    CHECK(PW::CheckPlace(own, pouch, 10, 1) == PW::PlaceProblem::Taken);
    CHECK(!PW::CheckPlace(own, pouch, 10, 3));
    const PickedUp pickup = Spread(PW::PlanPickup(own, 900, p.pouch, std::nullopt, 1));
    CHECK_MESSAGE((pickup.into == 10 && pickup.slot == 3), "[check-place] the pickup's first free place");
    CHECK(std::holds_alternative<PW::PlaceItem>(Only(p.Plan(own, nullptr, Move(15, 10, 3)))));
    CHECK(std::holds_alternative<PW::SwapItems>(Only(p.Plan(own, nullptr, Move(15, 10, 1)))));
    CHECK(p.Refused(own, nullptr, Move(15, Plans::kWearer, kPrimary)) == PW::ItemRefusal::WrongKind);
    CHECK_MESSAGE(PW::CheckPlace(own, PW::Placing{p.pouch, 14, 2}, 15, 1) == PW::PlaceProblem::Cycle, "[check-place] its own id");
}
