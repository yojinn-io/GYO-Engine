// The item rules as pure plans (world/ItemPlans.hpp), without a World: CheckPlace, PlanMove on the trees a request
// reaches. Carrying the effects out is the step's (ItemStepTests).

#include <doctest/doctest.h>

#include "ItemTestSupport.hpp"
#include "PickupPlanSupport.hpp"

#include "object_fps_pvp/world/ItemPlans.hpp"

#include <optional>
#include <set>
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
        return PW::ItemTree(rules, kWearer, rules.slots, 0,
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
    PW::MoveDecision Decide(const PW::ItemTree& own, const PW::ItemTree* searched, const PW::ItemOp& op,
                            const std::set<K::EntityId>& taken = {}) const {
        std::optional<PW::SearchedReach> reach;
        if (searched != nullptr) reach.emplace(*searched, revealed);
        return PW::PlanMove(PW::MoveReach{own, reach, taken}, op);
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
    CHECK_MESSAGE(refusal(Move(10, Plans::kWearer, kPocket1 + 1)) == PW::ItemRefusal::WrongKind, "[plan-wrong-kind] a pack into a pocket");
    CHECK_MESSAGE(refusal(Move(14, 14, 1)) == PW::ItemRefusal::Cycle, "[plan-cycle] into itself");
    CHECK_MESSAGE(refusal(Move(14, 15, 1)) == PW::ItemRefusal::Cycle, "[plan-cycle] into what is inside it");
    CHECK_MESSAGE(refusal(Split(11, Plans::kWearer, kPocket1 + 1, 0)) == PW::ItemRefusal::BadCount, "[plan-bad-count] none");
    CHECK(refusal(Split(11, Plans::kWearer, kPocket1 + 1, 50)) == PW::ItemRefusal::BadCount);
    CHECK(refusal(Split(14, 10, 3, 1)) == PW::ItemRefusal::BadCount);
    CHECK_MESSAGE(refusal(Move(11, 10, 2)) == PW::ItemRefusal::SlotTaken, "[plan-slot-taken] another item");
    CHECK_MESSAGE(refusal(Split(11, Plans::kWearer, kPocket1, 5)) == PW::ItemRefusal::SlotTaken, "[plan-slot-taken] a split onto itself");
    const PW::ItemTree full = p.Own(60);
    CHECK_MESSAGE(p.Refused(full, nullptr, Move(12, Plans::kWearer, kPocket1)) == PW::ItemRefusal::SlotTaken,
                  "[plan-slot-taken] a full stack takes none");
    // Taken off the ground in this step (the pack on the wearer's back, the nails in its pocket; and, as a test of the
    // order, the nails in the lying pack not revealed): not dropped; moved, as anything else.
    const std::set<K::EntityId> taken{10, 11, 52};
    const auto takenRefusal = [&](const PW::ItemOp& op) {
        const PW::MoveDecision decision = p.Decide(own, &lying, op, taken);
        const PW::ItemRefusal* refused = std::get_if<PW::ItemRefusal>(&decision);
        return refused != nullptr ? std::optional<PW::ItemRefusal>(*refused) : std::nullopt;
    };
    CHECK_MESSAGE(takenRefusal(Drop(11)) == PW::ItemRefusal::TakenThisStep, "[plan-taken-this-step] a drop of what the step took off the ground");
    CHECK(takenRefusal(Drop(10)) == PW::ItemRefusal::TakenThisStep);
    CHECK_MESSAGE(takenRefusal(Drop(52)) == PW::ItemRefusal::NotRevealed, "[plan-taken-this-step] after NotRevealed");
    CHECK_MESSAGE(!takenRefusal(Drop(12)), "[plan-taken-this-step] what the step did not take off the ground drops");
    CHECK_MESSAGE(!takenRefusal(Move(11, Plans::kWearer, kPocket1 + 1)), "[plan-taken-this-step] a move to another of its own slots is not refused");
    CHECK(!takenRefusal(Split(11, Plans::kWearer, kPocket1 + 1, 5)));
    // Searching nothing: the pack on the ground is out of reach.
    CHECK(std::holds_alternative<PW::NotHeld>(p.Decide(own, nullptr, Move(51, Plans::kWearer, kPocket1 + 1))));
    CHECK(p.Refused(own, nullptr, Move(11, Plans::kLying, 3)) == PW::ItemRefusal::OutOfReach);
}

TEST_CASE("world: item plans: TooDeep counts the item's whole tree from the holder's depth") {
    const Plans p;
    std::vector<PW::HeldEntry> held{{100, kBackpack, p.pack, std::nullopt, Plans::kWearer}};
    for (K::EntityId id = 101; id <= 106; ++id) held.push_back({id, 1, p.pouch, std::nullopt, id - 1});
    held.push_back({200, 2, p.pouch, std::nullopt, 100});
    held.push_back({201, 1, p.pouch, std::nullopt, 200});
    held.push_back({202, 3, p.pouch, std::nullopt, 100});
    const PW::ItemTree tree(p.rules, Plans::kWearer, p.rules.slots, 0, held);
    REQUIRE(tree.DepthOf(106) == 7);
    CHECK_MESSAGE(p.Refused(tree, nullptr, Move(200, 106, 1)) == PW::ItemRefusal::TooDeep, "[plan-too-deep] 7 + 2 > 8");
    const PW::MoveDecision fits = p.Decide(tree, nullptr, Move(202, 106, 1));
    CHECK_MESSAGE((std::holds_alternative<PW::MovePlan>(fits) && std::holds_alternative<PW::PlaceItem>(std::get<PW::MovePlan>(fits).effect)),
                  "[plan-too-deep] 7 + 1 fits");
    CHECK_MESSAGE(p.Refused(tree, nullptr, Move(101, 106, 1)) == PW::ItemRefusal::Cycle, "[check-place-order] a cycle before too deep");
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
    CHECK(p.Refused(own, nullptr, Move(15, 10, 1)) == PW::ItemRefusal::SlotTaken);
    CHECK(p.Refused(own, nullptr, Move(15, Plans::kWearer, kPrimary)) == PW::ItemRefusal::WrongKind);
    CHECK_MESSAGE(PW::CheckPlace(own, PW::Placing{p.pouch, 14, 2}, 15, 1) == PW::PlaceProblem::Cycle, "[check-place] its own id");
}
