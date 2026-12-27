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
TEST_CASE("world: item plans: a pack leaves the back with what is in it, into a pocket, never into a pack; one not worn has no slots; a container that is not worn at all holds items anywhere") {
    const Plans p;
    const PW::ItemTree full = p.Own();
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(p.Plan(full, nullptr, Move(10, Plans::kWearer, kPocket1 + 1)).effect), "[pvp-pack-full-pocket] into a pocket");
    CHECK_MESSAGE(p.Refused(full, nullptr, Move(10, Plans::kWearer, kPocket1)) == PW::ItemRefusal::SlotTaken, "nails are not worn in its place");
    CHECK_MESSAGE(p.Refused(full, nullptr, Move(14, Plans::kWearer, kBackpack)) == PW::ItemRefusal::WrongKind, "a pouch is not worn");
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(p.Plan(full, nullptr, Move(14, 10, 5)).effect), "a pouch goes with what is in it");
    // A spare pack in the pocket, the one worn full or empty: they change places, whichever is moved.
    const auto wearing = [&](const bool nails, const K::EntityId in, const std::uint32_t slot) {
        std::vector<PW::HeldEntry> held{{10, kBackpack, p.pack, std::nullopt, Plans::kWearer}, {20, slot, p.pack, std::nullopt, in}};
        if (nails) held.push_back({21, 9, p.nails, 5, 10});
        return PW::ItemTree(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, held);
    };
    const PW::ItemTree spare = wearing(true, Plans::kWearer, kPocket1);
    for (const PW::ItemOp& op : {Move(20, Plans::kWearer, kBackpack), Move(10, Plans::kWearer, kPocket1)}) {
        CHECK_MESSAGE(std::holds_alternative<PW::SwapItems>(p.Plan(spare, nullptr, op).effect), "[pvp-pack-full-pocket] the one worn, full, changed for it: " << op.item);
    }
    CHECK_MESSAGE(p.Refused(wearing(false, 10, 2), nullptr, Move(20, Plans::kWearer, kBackpack)) == PW::ItemRefusal::SlotTaken, "[pvp-pack-not-nested] the one worn does not go where the spare is");
    CHECK_MESSAGE(std::holds_alternative<PW::SwapItems>(p.Plan(wearing(false, Plans::kWearer, kPocket1), nullptr, Move(20, Plans::kWearer, kBackpack)).effect),
                  "[pvp-pack-pocket] both empty: they change places");
    // Into no pack, empty or not: the one worn, itself, one on the ground; one there already comes out, and not back in.
    CHECK_MESSAGE(p.Refused(spare, nullptr, Move(20, 10, 3)) == PW::ItemRefusal::WrongKind, "[pvp-pack-not-nested] into the one worn");
    CHECK_MESSAGE(p.Refused(full, nullptr, Move(10, 10, 3)) == PW::ItemRefusal::WrongKind, "[pvp-pack-not-nested] into itself");
    const PW::ItemTree bag(p.rules, Plans::kLying, p.rules.items[p.pack.definition].container, 1, {});
    CHECK_MESSAGE(p.Refused(spare, &bag, Move(20, Plans::kLying, 1)) == PW::ItemRefusal::WrongKind, "[pvp-pack-not-nested] into one on the ground");
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(p.Plan(wearing(false, 10, 2), nullptr, Move(20, Plans::kWearer, kPocket1)).effect), "[pvp-pack-not-nested] out");
    CHECK_MESSAGE(p.Refused(wearing(false, 10, 2), nullptr, Move(20, 10, 3)) == PW::ItemRefusal::WrongKind, "[pvp-pack-not-nested] nor to another slot of it");
    // Not worn: no slots.
    const std::size_t packSlots = p.rules.items[p.pack.definition].container.size();
    CHECK_MESSAGE(p.Refused(spare, nullptr, Move(21, 20, 1)) == PW::ItemRefusal::NoSuchSlot, "[pvp-pack-closed] in a pocket");
    CHECK_MESSAGE((spare.SlotsOf(20).empty() && spare.SlotsOf(10).size() == packSlots), "[pvp-pack-closed]");
    CHECK_MESSAGE(spare.Places().size() == p.rules.characters.Player().equipmentSlots.size() + packSlots, "[pvp-pack-closed] none of its slots is a place");
    CHECK_MESSAGE(wearing(false, 10, 2).SlotsOf(20).empty(), "[pvp-pack-closed] one in another already (a save of before)");
    const PW::ItemTree shut(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, {{10, kPocket1, p.pack, std::nullopt, Plans::kWearer}, {14, 2, p.pouch, std::nullopt, 10}});
    CHECK_MESSAGE((shut.SlotsOf(14).empty() && full.SlotsOf(14).size() == 1U), "[pvp-pack-closed] nor what is in one, a container too");
    CHECK_MESSAGE(bag.SlotsOf(Plans::kLying).size() == packSlots, "[pvp-pack-closed] on the ground it holds items");
    // An item the rules do not know (a save's), and a holder that is not in the tree.
    const PW::ItemTree odd(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, {{30, kPocket1, PW::Item{static_cast<std::uint32_t>(p.rules.items.size())}, std::nullopt, Plans::kWearer}});
    CHECK_MESSAGE((odd.SlotsOf(30).empty() && odd.SlotsOf(31).empty()), "[pvp-pack-closed] nor has an unknown item, or none, slots");
}

// The user's answers of 2026-12-23 (pvp-pack-rules declaration 6 and 8): a pack leaves the back whole for the ground or for
// a corpse's back, and comes from one; one's own is put down first.
TEST_CASE("world: item plans: the pack worn goes to the ground, and from back to back where none is worn, with what is in it; between two holders what is worn is never changed") {
    const Plans p;
    const PW::ItemTree own = p.Own();
    CHECK_MESSAGE(std::holds_alternative<PW::DetachItem>(p.Plan(own, nullptr, Drop(10)).effect), "[pvp-pack-whole] dropped");
    const auto wearer = [&](const std::vector<PW::HeldEntry>& held) { return PW::ItemTree(p.rules, Plans::kWearer, p.rules.characters.Player().equipmentSlots, 0, held); };
    const auto corpse = [&](const std::vector<PW::HeldEntry>& held) { return PW::ItemTree(p.rules, Plans::kLying, p.rules.characters.Player().equipmentSlots, 0, held); };
    const PW::HeldEntry theirs{51, kBackpack, p.pack, std::nullopt, Plans::kLying};
    const PW::ItemTree full = corpse({theirs, {52, 1, p.nails, 10, 51}});
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(p.Plan(wearer({}), &full, Move(51, Plans::kWearer, kBackpack)).effect), "[pvp-pack-whole] the corpse's put on");
    const PW::ItemTree bare = corpse({});
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(p.Plan(own, &bare, Move(10, Plans::kLying, kBackpack)).effect), "[pvp-pack-whole] the player's put on it");
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(p.Plan(own, &full, Move(51, Plans::kWearer, kPocket1 + 1)).effect), "[pvp-pack-full-pocket] the corpse's into a pocket, one's own worn");
    CHECK_MESSAGE(std::holds_alternative<PW::PlaceItem>(p.Plan(own, &full, Move(51, Plans::kLying, kPocket1 + 1)).effect), "[pvp-pack-full-pocket] into one of its own");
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
    CHECK_MESSAGE(p.Refused(own, &chest, Move(10, Plans::kLying, 1)) == PW::ItemRefusal::NotEmpty, "[pvp-pack-not-empty] one's own, not empty, into a chest");
    const PW::ItemTree carrying = wearer({{20, kPocket1, p.pack, std::nullopt, Plans::kWearer}, {21, 1, p.nails, 5, 20}});
    CHECK_MESSAGE(p.Refused(carrying, &chest, Move(51, Plans::kWearer, kPocket1)) == PW::ItemRefusal::NotEmpty, "[pvp-pack-not-empty] a pocket's changed for a chest's");
    // What neither wears changes places as before.
    CHECK_MESSAGE(std::holds_alternative<PW::SwapItems>(p.Plan(emptyOwn, &chest, Move(51, Plans::kWearer, kPocket1)).effect), "[pvp-worn-not-changed] a pocket's and a chest's");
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
    CHECK_MESSAGE((std::holds_alternative<PW::MovePlan>(fits) && std::holds_alternative<PW::PlaceItem>(std::get<PW::MovePlan>(fits).effect)),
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
        const PW::PlaceItem* place = std::get_if<PW::PlaceItem>(&plan.effect);
        REQUIRE_MESSAGE(place != nullptr, "[plan-place]");
        CHECK((place->item == 11 && place->holder == Plans::kWearer && place->slot == kPocket1 + 1));
        own.Move(11, Plans::kWearer, kPocket1 + 1);
        const PW::MovePlan stay = p.Plan(own, nullptr, Move(11, Plans::kWearer, kPocket1 + 1));
        CHECK_MESSAGE(std::holds_alternative<std::monostate>(stay.effect), "[plan-place] already there");
    }
    SUBCASE("a merge, a merge that empties the stack, a split onto a stack") {
        PW::ItemTree own = p.Own();
        PW::MovePlan plan = p.Plan(own, nullptr, Move(12, Plans::kWearer, kPocket1));
        const PW::MoveCount* count = std::get_if<PW::MoveCount>(&plan.effect);
        REQUIRE_MESSAGE(count != nullptr, "[plan-merge]");
        CHECK_MESSAGE((count->from == 12 && count->onto == 11 && count->count == 10 && plan.left == 20), "[plan-merge] up to the item's stack");
        PW::ItemTree some = p.Own(20);
        plan = p.Plan(some, nullptr, Move(12, Plans::kWearer, kPocket1));
        CHECK((std::get<PW::MoveCount>(plan.effect).count == 30 && plan.left == 0));
        PW::ItemTree split = p.Own();
        plan = p.Plan(split, nullptr, Split(12, Plans::kWearer, kPocket1, 25));
        CHECK_MESSAGE((std::get<PW::MoveCount>(plan.effect).count == 10 && plan.left == 15), "[plan-split-merge] what fits");
    }
    SUBCASE("onto an item it adds nothing to, each going where the other was: they change places") {
        const auto swapped = [&](const PW::ItemTree& own, const PW::ItemTree* searched, const PW::ItemOp& op) {
            const PW::MovePlan plan = p.Plan(own, searched, op);
            const PW::SwapItems* swap = std::get_if<PW::SwapItems>(&plan.effect);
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
        const PW::SplitNew* made = std::get_if<PW::SplitNew>(&plan.effect);
        REQUIRE_MESSAGE(made != nullptr, "[plan-split-new]");
        CHECK((made->from == 11 && made->holder == Plans::kWearer && made->slot == kPocket1 + 1 && made->count == 5));
        plan = p.Plan(own, nullptr, Drop(10));
        REQUIRE_MESSAGE(std::holds_alternative<PW::DetachItem>(plan.effect), "[plan-drop]");
    }
    SUBCASE("between the wearer's tree and the searched one: from one, into the other") {
        PW::ItemTree own = p.Own();
        PW::ItemTree lying = p.Lying();
        PW::MovePlan plan = p.Plan(own, &lying, Move(51, Plans::kWearer, kPocket1 + 1));
        REQUIRE(std::holds_alternative<PW::PlaceItem>(plan.effect));
        CHECK_MESSAGE((plan.from == PW::Reached::Searched && plan.into == PW::Reached::Own), "[plan-searched] from the searched tree");
        plan = p.Plan(own, &lying, Move(14, Plans::kLying, 3));
        CHECK_MESSAGE((plan.from == PW::Reached::Own && plan.into == PW::Reached::Searched), "[plan-searched] into the searched tree");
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
    CHECK(std::holds_alternative<PW::PlaceItem>(p.Plan(own, nullptr, Move(15, 10, 3)).effect));
    CHECK(std::holds_alternative<PW::SwapItems>(p.Plan(own, nullptr, Move(15, 10, 1)).effect));
    CHECK(p.Refused(own, nullptr, Move(15, Plans::kWearer, kPrimary)) == PW::ItemRefusal::WrongKind);
    CHECK_MESSAGE(PW::CheckPlace(own, PW::Placing{p.pouch, 14, 2}, 15, 1) == PW::PlaceProblem::Cycle, "[check-place] its own id");
}
