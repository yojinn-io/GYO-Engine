// One step of item moves as one unit of work (world/ItemStep.hpp), read from a World: an effect is carried out wherever
// the step has its item -- a tree or the ground; each item the step changed is told once, as the step found it and as
// it left it.

#include <doctest/doctest.h>

#include "ItemTestSupport.hpp"

#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/ItemStep.hpp"

#include <map>
#include <optional>
#include <variant>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

using WorldStep = PW::ItemStep<K::World, K::World, K::World, K::World, K::World>;

// A wearer: a pack on its back; nails in its first pocket; in the pack, 30 nails (slot 1) and a pouch (slot 2) with a
// pouch inside it. Beside it on the ground: a pack with 20 nails (slot 1, revealed to the wearer) and 10 (slot 2); a
// box of 15 nails.
struct Worn {
    ItemMatch match;
    K::EntityId wearer = 0;
    K::EntityId pack = 0;
    K::EntityId pocket = 0;
    K::EntityId thirty = 0;
    K::EntityId outer = 0;
    K::EntityId inner = 0;
    K::EntityId lying = 0;
    K::EntityId twenty = 0;
    K::EntityId box = 0;

    explicit Worn(const std::uint32_t pocketCount = 50) {
        const std::uint32_t pouch = AddPouch(match.World());
        const PW::GameRules& rules = Rules();
        const std::uint32_t packDefinition = *PW::FindItem(rules, "pack_basic");
        const std::uint32_t nails = *PW::FindItem(rules, "nail_ammo");
        wearer = match.Carrying({});
        pack = match.Put(packDefinition, wearer, kBackpack);
        pocket = match.Put(nails, wearer, kPocket1, pocketCount);
        thirty = match.Put(nails, pack, 1, 30);
        outer = match.Put(pouch, pack, 2);
        inner = match.Put(pouch, outer, 1);
        lying = match.Lay(packDefinition, {8.5F, 0.0F, 8.0F});
        twenty = match.Put(nails, lying, 1, 20);
        match.Put(nails, lying, 2, 10);
        box = match.Lay(nails, {9.5F, 0.0F, 8.0F});
        match.World().Insert(box, PW::Stack{15});
        match.Run(2);
    }
    const PW::GameRules& Rules() { return *match.World().Resource<PW::GameRules>(); }
    WorldStep Step() {
        K::World& world = match.World();
        return WorldStep(Rules(), world, world, world, world, world);
    }
    // The plan of a request on the step's trees (REQUIRE: a plan, not a refusal); searching: the wearer searches the
    // pack on the ground.
    PW::MovePlan Plan(WorldStep& step, const PW::ItemOp& op, const bool searching = false) {
        PW::Revealed revealed;
        revealed.Add(lying, twenty);
        std::optional<PW::SearchedReach> reach;
        if (searching) reach.emplace(*step.SearchedTree(lying), revealed);
        const PW::MoveDecision decision = PW::PlanMove(PW::MoveReach{step.PlayerTree(wearer), reach}, op);
        REQUIRE_MESSAGE(std::holds_alternative<PW::MovePlan>(decision), "a plan, not a refusal");
        return std::get<PW::MovePlan>(decision);
    }
};

} // namespace

TEST_CASE("world: item step: Apply carries an effect out on the trees, wherever the step has its item") {
    Worn worn;
    {
        WorldStep step = worn.Step();
        PW::ItemTree& own = step.PlayerTree(worn.wearer);
        const PW::MovePlan plan = worn.Plan(step, Move(worn.pocket, worn.wearer, kPocket1 + 1));
        CHECK(step.Apply(plan.effect).empty());
        CHECK_MESSAGE(own.Find(worn.pocket)->slot == kPocket1 + 1, "[apply-place] the same tree: its slot");
    }
    {
        WorldStep step = worn.Step();
        PW::ItemTree& own = step.PlayerTree(worn.wearer);
        step.Apply(worn.Plan(step, Move(worn.thirty, worn.wearer, kPocket1)).effect);
        CHECK_MESSAGE((own.Find(worn.pocket)->count == 60U && own.Find(worn.thirty)->count == 20U), "[apply-merge]");
    }
    {
        WorldStep step = worn.Step();
        PW::ItemTree& own = step.PlayerTree(worn.wearer);
        step.Apply(worn.Plan(step, Split(worn.thirty, worn.wearer, kPocket1, 25)).effect);
        CHECK((own.Find(worn.pocket)->count == 60U && own.Find(worn.thirty)->count == 20U));
    }
    {
        Worn few(20);
        WorldStep step = few.Step();
        PW::ItemTree& own = step.PlayerTree(few.wearer);
        step.Apply(few.Plan(step, Move(few.thirty, few.wearer, kPocket1)).effect);
        CHECK_MESSAGE((own.Find(few.thirty) == nullptr && own.Find(few.pocket)->count == 50U), "[apply-merge] the emptied stack leaves the tree");
    }
    {
        WorldStep step = worn.Step();
        PW::ItemTree& own = step.PlayerTree(worn.wearer);
        const PW::MovePlan split = worn.Plan(step, Split(worn.pocket, worn.wearer, kPocket1 + 1, 5));
        CHECK_MESSAGE(step.Apply(split.effect, PW::WorldSays{.made = 900}) == std::vector<K::EntityId>{900}, "[apply-split-new] the new stack joins");
        CHECK_MESSAGE((own.Find(900)->count == 5U && own.Find(900)->in == worn.wearer && own.Find(worn.pocket)->count == 45U),
                      "[apply-split-new] the rest stays");
        const PW::OnGround landing{{1.0F, 0.0F, 2.0F}, 0.5F};
        step.Apply(worn.Plan(step, Drop(worn.pack)).effect, PW::WorldSays{.landing = landing});
        CHECK_MESSAGE((own.Find(worn.pack) == nullptr && own.Find(worn.outer) == nullptr && own.Find(worn.inner) == nullptr && own.Find(worn.thirty) == nullptr),
                      "[apply-drop] with what is inside it");
        const PW::LyingItem* dropped = step.OnGroundNow(worn.pack);
        REQUIRE_MESSAGE(dropped != nullptr, "[apply-drop] on the ground");
        CHECK_MESSAGE((dropped->on == landing && dropped->inside.Find(worn.inner)->in == worn.outer && dropped->inside.Find(worn.thirty)->count == 30U),
                      "[apply-drop] where it lands, with what is inside it");
    }
    {
        // An empty pack in a pocket, where it has no slots: dropped, it is a holder with its own.
        WorldStep step = worn.Step();
        const K::EntityId spare = worn.match.Put(*PW::FindItem(worn.Rules(), "pack_basic"), worn.wearer, kPocket1 + 3);
        worn.match.Run(1);
        REQUIRE(step.PlayerTree(worn.wearer).SlotsOf(spare).empty());
        step.Apply(worn.Plan(step, Drop(spare)).effect, PW::WorldSays{.landing = PW::OnGround{{1.0F, 0.0F, 2.0F}, 0.5F}});
        REQUIRE_MESSAGE(step.SearchedTree(spare) != nullptr, "[pvp-pack-dropped] searched as any other");
        CHECK_MESSAGE(step.SearchedTree(spare)->SlotsOf(spare).size() == worn.Rules().items[*PW::FindItem(worn.Rules(), "pack_basic")].container.size(), "[pvp-pack-dropped]");
    }
    {
        WorldStep step = worn.Step();
        PW::ItemTree& own = step.PlayerTree(worn.wearer);
        PW::ItemTree& searched = *step.SearchedTree(worn.lying);
        PW::MovePlan plan = worn.Plan(step, Move(worn.twenty, worn.wearer, kPocket1 + 1), true);
        REQUIRE(plan.from == PW::Reached::Searched);
        CHECK(step.Apply(plan.effect) == std::vector<K::EntityId>{worn.twenty});
        CHECK((searched.Find(worn.twenty) == nullptr && own.Find(worn.twenty)->in == worn.wearer));
        plan = worn.Plan(step, Move(worn.outer, worn.lying, 3), true);
        REQUIRE(plan.into == PW::Reached::Searched);
        CHECK_MESSAGE(step.Apply(plan.effect) == (std::vector<K::EntityId>{worn.outer, worn.inner}), "[apply-place] the subtree joins");
        CHECK((searched.Find(worn.outer)->in == worn.lying && searched.Find(worn.inner)->in == worn.outer && own.Find(worn.outer) == nullptr));
        CHECK(searched.DepthOf(worn.outer) == 2);
    }
    {
        // A pickup: the box's effects (10 onto the pocket's 50, the rest whole into the next pocket) from the ground.
        WorldStep step = worn.Step();
        PW::ItemTree& own = step.PlayerTree(worn.wearer);
        // The step reads the box where E finds it: on the ground.
        const PW::LyingItem* box = step.OnGroundNow(worn.box);
        REQUIRE_MESSAGE((box != nullptr && box->count == 15U), "[step-ground] read off the ground");
        const PW::PickupPlan plan = PW::PlanPickup(own, worn.box, box->item, box->count, box->inside.HeightOf(worn.box));
        REQUIRE(plan.effects.size() == 2);
        for (const PW::MoveEffect& effect : plan.effects) step.Apply(effect);
        CHECK_MESSAGE((own.Find(worn.pocket)->count == 60U && own.Find(worn.box)->count == 5U && own.Find(worn.box)->slot == kPocket1 + 1),
                      "[step-ground] what the box gave and what of it went in whole");
        CHECK_MESSAGE(step.OnGroundNow(worn.box) == nullptr, "[step-ground] taken: no longer on the ground");
        CHECK_MESSAGE((step.TakenOffGround().contains(worn.box) && !step.TakenOffGround().contains(worn.pocket)), "[step-ground] taken in this step");
        CHECK(step.Exists(worn.box));
    }
    {
        // A box merged away whole: gone from the ground and from the step.
        Worn full(45);
        WorldStep step = full.Step();
        PW::ItemTree& own = step.PlayerTree(full.wearer);
        const PW::LyingItem* box = step.OnGroundNow(full.box);
        REQUIRE(box != nullptr);
        const PW::PickupPlan plan = PW::PlanPickup(own, full.box, box->item, box->count, 1);
        REQUIRE(plan.effects.size() == 1);
        step.Apply(plan.effects.front());
        CHECK_MESSAGE((own.Find(full.pocket)->count == 60U && step.OnGroundNow(full.box) == nullptr && !step.Exists(full.box)),
                      "[step-ground] merged away: gone");
    }
}

TEST_CASE("world: item step: Changes tells each item the step changed once, as the step found it and as it left it") {
    Worn worn;
    WorldStep step = worn.Step();
    PW::ItemTree& own = step.PlayerTree(worn.wearer);
    // E at the box: 10 onto the pocket, 5 whole into the next pocket.
    const PW::LyingItem* box = step.OnGroundNow(worn.box);
    REQUIRE(box != nullptr);
    for (const PW::MoveEffect& effect : PW::PlanPickup(own, worn.box, box->item, box->count, 1).effects) {
        step.Apply(effect);
    }
    // 10 of the pack's 30 split into its slot 3, then the 20 left onto them; the outer pouch dropped.
    step.Apply(worn.Plan(step, Split(worn.thirty, worn.pack, 3, 10)).effect, PW::WorldSays{.made = 900});
    step.Apply(worn.Plan(step, Move(worn.thirty, worn.pack, 3)).effect);
    const PW::OnGround landing{{1.0F, 0.0F, 2.0F}, 0.5F};
    step.Apply(worn.Plan(step, Drop(worn.outer)).effect, PW::WorldSays{.landing = landing});
    CHECK_MESSAGE(!step.Exists(worn.thirty), "[step-changes] merged away: gone");

    std::map<K::EntityId, PW::ItemChange> changes;
    for (const PW::ItemChange& change : step.Changes()) CHECK_MESSAGE(changes.emplace(change.item, change).second, "[step-changes] once each: " << change.item);
    CHECK_MESSAGE(changes.size() == 5U, "[step-changes] only what changed (the pack and the inner pouch did not)");
    using State = PW::ItemState;
    REQUIRE(changes.contains(worn.pocket));
    CHECK_MESSAGE((changes[worn.pocket].was == State{PW::ItemIn{worn.wearer, kPocket1}, 50} && changes[worn.pocket].now == State{PW::ItemIn{worn.wearer, kPocket1}, 60}),
                  "[step-changes] a count");
    REQUIRE(changes.contains(worn.box));
    CHECK_MESSAGE((std::holds_alternative<PW::OnGround>(changes[worn.box].was.at) && changes[worn.box].was.count == 15U &&
                   changes[worn.box].now == State{PW::ItemIn{worn.wearer, kPocket1 + 1}, 5}),
                  "[step-changes] off the ground");
    REQUIRE(changes.contains(worn.thirty));
    CHECK_MESSAGE(!changes[worn.thirty].now, "[step-changes] gone");
    REQUIRE(changes.contains(900));
    CHECK_MESSAGE((changes[900].made && changes[900].was == State{PW::ItemIn{worn.pack, 3}, 10} && changes[900].now == State{PW::ItemIn{worn.pack, 3}, 30}),
                  "[step-changes] made in the step: as it was made, as the step left it");
    REQUIRE(changes.contains(worn.outer));
    CHECK_MESSAGE((changes[worn.outer].now == State{landing, std::nullopt}), "[step-changes] onto the ground");
}
