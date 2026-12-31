// The items on the ground and the pickup points (world/Pickups.hpp; inventory-i2 declaration section 4), from outside,
// with the shipped content: the shipped interaction rules give an item on the ground a reach of 2 m, and pvp_arena's
// scene has seven pickup points: a Nailer with a full magazine at (6.5, 0, 5.5) coming back after 30 s (id 201), and two
// boxes of 60 nails at (7.0, 0, 5.0) and (7.4, 0, 5.0) coming back after 15 s (ids 202, 203); the AK with a full
// magazine at (6.5, 0, 6.5), 30 s (id 204), and two boxes of 60 rifle rounds at (7.3, 0, 6.3) and (7.7, 0, 6.3), 15 s
// (ids 205, 206; weapon-switch declaration 0.6); a backpack at (3.0, 0, 9.0), 30 s (id 207), away from the others. An
// eighth (id 208) places from a loot table: LootTests.cpp.
#include <doctest/doctest.h>

#include "PickupPlanSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include "engine/net/Replication.hpp"
#include "engine/rollback/Runtime.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <random>
#include <set>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

constexpr K::EntityId kGunPoint = PW::SceneEntity(201);
constexpr K::EntityId kAmmoPointA = PW::SceneEntity(202);
constexpr K::EntityId kAmmoPointB = PW::SceneEntity(203);
constexpr K::EntityId kRiflePoint = PW::SceneEntity(204);
constexpr K::EntityId kRifleAmmoPoint = PW::SceneEntity(205);
constexpr K::EntityId kScreen = 6'900'001;
constexpr std::uint32_t kPrimary = 1;
constexpr std::uint32_t kSecondary = 2;
constexpr std::uint32_t kPocket1 = 3;
// The six pockets' slots (the last two come after the backpack's).
constexpr std::array<std::uint32_t, 6> kPockets{3, 4, 5, 6, 8, 9};

std::size_t Training() {
    const auto arena = ShippedContent()->FindArena("pvp_training_v1");
    REQUIRE(arena.has_value());
    return *arena;
}

std::uint32_t Definition(const std::string& id) {
    const auto found = PW::FindItem(PW::GameRulesOf(*ShippedContent(), MatchTables(*ShippedContent(), Survival()), Training()), id);
    REQUIRE(found.has_value());
    return *found;
}

// The point's item now on the ground (0: none).
K::EntityId PointItem(K::World& world, const K::EntityId point) {
    const PW::PickupSlot* slot = world.Get<PW::PickupSlot>(point);
    REQUIRE(slot != nullptr);
    return slot->item != 0 && world.Get<PW::OnGround>(slot->item) != nullptr ? slot->item : 0;
}

// The yaw and pitch that look from a body's eye at a point.
std::pair<float, float> Aim(K::World& world, const PW::PlayerBody& body, const Math::Vec3& at) {
    const float eye = sim::EyeHeight(world.Resource<PW::GameRules>()->characters.Player().bodySize, body.crouched != 0);
    const Math::Vec3 d = at - (body.feet + Math::Vec3{0.0F, eye, 0.0F});
    return {std::atan2(d.x, d.z), std::atan2(-d.y, std::sqrt(d.x * d.x + d.z * d.z))};
}

// The top of an item's box on the ground, at its centre.
Math::Vec3 TopOf(K::World& world, const K::EntityId item) {
    REQUIRE(world.Get<PW::OnGround>(item) != nullptr);
    const PW::OnGround& lying = *world.Get<PW::OnGround>(item);
    const PW::Item& what = *world.Get<PW::Item>(item);
    return lying.position + Math::Vec3{0.0F, world.Resource<PW::GameRules>()->items[what.definition].ground.size.y, 0.0F};
}

std::uint32_t CountOf(K::World& world, const K::EntityId item) {
    const PW::Stack* stack = world.Get<PW::Stack>(item);
    REQUIRE(stack != nullptr);
    return stack->count;
}

struct PickupMatch : PlayedMatch {
    explicit PickupMatch(const std::size_t arena = 0) : PlayedMatch(ShippedContent(), Survival(), arena) { Run(3); }
    // Looks at a point and holds key for exactly one fixed step (players: each looks at its own point), then lets go.
    void Step(const std::vector<std::pair<K::EntityId, Math::Vec3>>& players, const PW::PressKey key = PW::kPressInteract) {
        for (const auto& [id, at] : players) {
            const auto [yaw, pitch] = Aim(World(), Body(id), at);
            PW::PlayerInput input;
            input.present = 1;
            input.yaw = yaw;
            input.pitch = pitch;
            input.Press(key, true);
            Steer(id, input);
        }
        const std::uint64_t tick = TickOf(World());
        while (TickOf(World()) == tick) Run(1);
        for (const auto& [id, at] : players) {
            const auto [yaw, pitch] = Aim(World(), Body(id), at);
            Steer(id, PW::PlayerInput{.yaw = yaw, .pitch = pitch, .present = 1});
        }
        Run(3);
    }
    void PickAt(const K::EntityId player, const K::EntityId item) { Step({{player, TopOf(World(), item)}}); }
    K::EntityId InSlot(const K::EntityId holder, const std::uint32_t slot) {
        const PW::HeldItems* held = World().Get<PW::HeldItems>(holder);
        if (held == nullptr) return 0;
        for (const K::EntityId id : *held) {
            if (World().Get<PW::ItemIn>(id)->slot == slot) return id;
        }
        return 0;
    }
};

} // namespace

TEST_CASE("world: pickups: each point places its item on the ground; an arena without points has none") {
    PickupMatch match;
    const K::EntityId gun = PointItem(match.World(), kGunPoint);
    REQUIRE_MESSAGE(gun != 0, "[pu-spawn] the gun's point placed its item");
    CHECK(match.World().Get<PW::Item>(gun)->definition == Definition("nailer_v2"));
    CHECK(match.World().Get<PW::ItemIn>(gun) == nullptr);
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(gun)->rounds == 12, "[pu-spawn] the content's magazine");
    CHECK(match.World().Get<PW::WeaponTiming>(gun) != nullptr);
    CHECK(match.World().Get<PW::OnGround>(gun)->position.x == doctest::Approx(6.5F));
    for (const K::EntityId point : {kAmmoPointA, kAmmoPointB}) {
        const K::EntityId box = PointItem(match.World(), point);
        REQUIRE(box != 0);
        CHECK_MESSAGE(CountOf(match.World(), box) == 60, "[pu-spawn] the content's count");
    }
    // Reachable: its box, pose and Interactable, and the rules' ground item reach, follow from OnGround.
    CHECK(match.World().Get<PW::Interactable>(gun) != nullptr);
    CHECK(match.World().Get<P::Collider>(gun) != nullptr);
    REQUIRE(match.World().Get<PW::InteractionReach>(gun) != nullptr);
    CHECK_MESSAGE(match.World().Get<PW::InteractionReach>(gun)->metres == doctest::Approx(2.0F), "[pu-reach-ground] the rules' ground item reach");
    CHECK(*match.World().Get<T::Transform>(gun) ==
          PW::GroundPose(*match.World().Resource<PW::GameRules>(), *match.World().Get<PW::Item>(gun), *match.World().Get<PW::OnGround>(gun)));

    // The user's decision (map-is-map declaration 0.1): a scene object is the map's, whatever rules the match plays.
    PickupMatch bare(BareArena());
    CHECK_MESSAGE(bare.World().Keys<PW::OnGround>().empty(), "[pvp-map-is-map] an arena whose scene places no point has no item on the ground");
    CHECK(bare.World().Keys<PW::PickupPoint>().empty());
}

TEST_CASE("world: pickups: E at a gun on the ground picks it up into the first free slot and holds it; E at a box puts it in a pocket; a reload takes from it") {
    PickupMatch match;
    const K::EntityId gun = PointItem(match.World(), kGunPoint);
    const K::EntityId player = match.AddPlayer({6.5F, 0.0F, 4.5F}, 0.0F, {});
    match.Run(2);
    match.PickAt(player, gun);
    REQUIRE_MESSAGE(match.World().Get<PW::ItemIn>(gun) != nullptr, "[pu-local-pickup] E at the gun 1.8 m from the eye (reach 2 m) picks it up");
    CHECK(match.World().Get<PW::ItemIn>(gun)->holder == player);
    CHECK_MESSAGE(match.World().Get<PW::ItemIn>(gun)->slot == kPrimary, "[pu-local-pickup] into the primary slot");
    CHECK_MESSAGE(match.World().Get<PW::OnGround>(gun) == nullptr, "[pu-local-pickup] the same entity, no longer on the ground");
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->target == kPrimary, "[pu-local-pickup] empty-handed: it changes to the gun");
    CHECK_MESSAGE(match.World().Get<PW::Interactable>(gun) == nullptr, "[pu-local-pickup] held: no longer reachable");
    CHECK(match.World().Get<P::Collider>(gun) == nullptr);
    CHECK(match.World().Get<PW::InteractionReach>(gun) == nullptr);
    CHECK(match.World().Get<PW::Magazine>(gun)->rounds == 12);
    // A box of nails: into the first pocket, whole.
    const K::EntityId box = PointItem(match.World(), kAmmoPointA);
    match.World().GetMut<PW::PlayerBody>(player)->feet = {7.0F, 0.0F, 4.0F};
    match.Run(1);
    match.PickAt(player, box);
    REQUIRE(match.World().Get<PW::ItemIn>(box) != nullptr);
    CHECK_MESSAGE(match.World().Get<PW::ItemIn>(box)->slot == kPocket1, "[pu-local-pickup] into the first pocket");
    CHECK(CountOf(match.World(), box) == 60);
    // The change done (the default weapon put away, the gun taken out: 0.1 s and 0.833 s).
    match.Run(static_cast<int>(sim::TicksFor(1.0, static_cast<std::uint64_t>(kStep))));
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->slot == kPrimary, "[pu-local-pickup] empty-handed: then it holds the gun");
    // An empty magazine and R: the reload takes the nails from the pocket.
    match.World().GetMut<PW::Magazine>(gun)->rounds = 0;
    match.Press(player, PW::kPressReload);
    match.Run(4);
    match.Release(player);
    match.Run(150);
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(gun)->rounds == 12, "[pu-local-pickup] the reload fills the magazine");
    CHECK_MESSAGE(CountOf(match.World(), box) == 48, "[pu-local-pickup] from the box picked up");
}

TEST_CASE("world: pickups: an item beyond its reach, or behind a collider, is not picked up") {
    SUBCASE("beyond the ground item reach") {
        PickupMatch match;
        const K::EntityId gun = PointItem(match.World(), kGunPoint);
        const K::EntityId player = match.AddPlayer({6.5F, 0.0F, 3.9F}, 0.0F, {});
        match.Run(2);
        match.PickAt(player, gun);
        CHECK_MESSAGE(match.World().Get<PW::OnGround>(gun) != nullptr, "[pu-reach-ground] 2.2 m from the eye, beyond 2 m: it stays");
    }
    SUBCASE("a collider in between") {
        PickupMatch match;
        const K::EntityId gun = PointItem(match.World(), kGunPoint);
        const K::EntityId player = match.AddPlayer({6.5F, 0.0F, 4.5F}, 0.0F, {});
        match.World().Insert(kScreen, P::Collider{P::Shape{P::Cuboid{{0.3F, 0.05F, 0.3F}}}});
        match.World().Insert(kScreen, T::Transform{Math::Vec3{6.5F, 0.9F, 5.0F}});
        match.Run(2);
        match.PickAt(player, gun);
        CHECK_MESSAGE(match.World().Get<PW::OnGround>(gun) != nullptr, "[pu-wall-blocks-pickup] the view meets the collider first");
    }
}

TEST_CASE("world: interaction: a target's own reach decides; without one the rules'; the first collider met decides") {
    constexpr K::EntityId door = PW::SceneEntity(1);
    const auto open = [](PickupMatch& match) { return match.World().Get<PW::OnOffState>(door)->on != 0; };
    SUBCASE("a door with a reach beyond the rules' turns from farther") {
        PickupMatch match;
        match.World().Insert(door, PW::InteractionReach{2.0F});
        const K::EntityId player = match.AddPlayer({14.5F, 0.0F, 2.3F}, 0.0F, {});
        match.Run(2);
        match.Tap(player);
        CHECK_MESSAGE(open(match), "[pu-reach-own] 1.65 m away: within its own 2 m (the rules' 1.5 m would not)");
    }
    SUBCASE("a door with a reach short of the rules' does not turn within the rules'") {
        PickupMatch match;
        match.World().Insert(door, PW::InteractionReach{0.3F});
        const K::EntityId player = match.AddPlayer({14.5F, 0.0F, 3.5F}, 0.0F, {});
        match.Run(2);
        match.Tap(player);
        CHECK_MESSAGE(!open(match), "[pu-reach-own] 0.45 m away: beyond its own 0.3 m, within the rules' 1.5 m");
    }
    SUBCASE("a door without one keeps the rules'") {
        PickupMatch match;
        const K::EntityId player = match.AddPlayer({14.5F, 0.0F, 2.3F}, 0.0F, {});
        match.Run(2);
        match.Tap(player);
        CHECK_MESSAGE(!open(match), "[pu-reach-own] 1.65 m away, beyond the rules' 1.5 m");
    }
    SUBCASE("a target met first beyond its own reach stops the view: the one behind is not used") {
        PickupMatch match;
        match.World().Insert(door, PW::InteractionReach{2.0F});
        const float eye = sim::EyeHeight(match.World().Resource<PW::GameRules>()->characters.Player().bodySize, false);
        match.World().Insert(kScreen, P::Collider{P::Shape{P::Cuboid{{0.3F, 0.3F, 0.05F}}}});
        match.World().Insert(kScreen, T::Transform{Math::Vec3{14.5F, eye, 3.0F}});
        match.World().Insert(kScreen, PW::Interactable{});
        match.World().Insert(kScreen, PW::InteractionReach{0.3F});
        const K::EntityId player = match.AddPlayer({14.5F, 0.0F, 2.3F}, 0.0F, {});
        match.Run(2);
        match.Tap(player);
        CHECK_MESSAGE(!open(match), "[pu-reach-own] the screen 0.65 m away is beyond its 0.3 m: the view stops there");
    }
}

TEST_CASE("world: pickups: an item on the ground stops neither a body nor a shot") {
    PickupMatch match;
    const K::EntityId gun = PointItem(match.World(), kGunPoint);
    // Walking +Z through where the gun lies.
    const K::EntityId walker = match.AddPlayer({6.5F, 0.0F, 4.8F}, 0.0F, {});
    PW::PlayerInput forward;
    forward.present = 1;
    forward.forward = 1.0F;
    match.Steer(walker, forward);
    match.Run(60);
    CHECK_MESSAGE(match.Body(walker).feet.z > 6.0F, "[pu-ground-not-wall] the body walks over the gun: " << match.Body(walker).feet.z);
    CHECK(match.World().Get<PW::OnGround>(gun) != nullptr);
    // A shot at the gun meets the floor beyond it, not the gun.
    const K::EntityId shooter = match.AddPlayer({6.5F, 0.0F, 4.5F}, 0.0F, {{"nailer_v2", "primary", 12, 0}});
    match.Run(2);
    const Math::Vec3 top = TopOf(match.World(), gun);
    match.Step({{shooter, top}}, PW::kPressFire);
    const PW::ShotRecord& shot = *match.World().Get<PW::ShotRecord>(shooter);
    REQUIRE(shot.tick != 0);
    const PW::PlayerBody& body = match.Body(shooter);
    const float eye = sim::EyeHeight(match.World().Resource<PW::GameRules>()->characters.Player().bodySize, false);
    const float toTop = Math::Distance(body.feet + Math::Vec3{0.0F, eye, 0.0F}, top);
    CHECK_MESSAGE(shot.distance > toTop + 0.05F, "[pu-ground-not-wall] the shot passes the gun: " << shot.distance << " vs " << toTop);
}

// The test's own wearer: the root of the trees PlanPickup reads here (its items' holder).
constexpr K::EntityId kWearer = 1;
// The item picked up: it lies on the ground, in none of the trees here.
constexpr K::EntityId kLying = 900;
PW::ItemTree Worn(const PW::GameRules& rules, std::vector<PW::HeldEntry> held) { return PW::ItemTree(rules, kWearer, rules.characters.Player().equipmentSlots, 0, std::move(held)); }

TEST_CASE("world: pickups: PlanPickup puts a weapon in the first free slot of its kinds, adds a stack to stacks of the same item, and leaves the rest") {
    const PW::GameRules rules = PW::GameRulesOf(*ShippedContent(), MatchTables(*ShippedContent(), Survival()), Training());
    const PW::Item gun{Definition("nailer_v2")};
    const PW::Item nails{Definition("nail_ammo")};
    // Empty-handed: the gun into the primary slot.
    PW::PickupPlan plan = PW::PlanPickup(Worn(rules, {}), kLying, gun, std::nullopt, 1);
    CHECK_MESSAGE(!plan.refused, "[pu-plan-weapon]");
    CHECK_MESSAGE(Spread(plan).slot == kPrimary, "[pu-plan-weapon] the first free slot of its kind");
    // The first weapon slot taken: the second, whatever weapon it is. Both taken: the first free pocket.
    std::vector<PW::HeldEntry> armed{{100, kPrimary, gun, std::nullopt, kWearer}};
    plan = PW::PlanPickup(Worn(rules, armed), kLying, gun, std::nullopt, 1);
    CHECK_MESSAGE(Spread(plan).slot == kSecondary, "[pvp-weapon-slots-alike] the second weapon slot");
    armed.push_back({101, kSecondary, PW::Item{Definition("patchwood_ak")}, std::nullopt, kWearer});
    plan = PW::PlanPickup(Worn(rules, armed), kLying, gun, std::nullopt, 1);
    CHECK_MESSAGE(Spread(plan).slot == kPocket1, "[pu-plan-weapon] the weapon slots taken: a pocket");
    // The pockets taken too: nowhere, though the backpack's slot is free (a slot of another kind).
    for (const std::uint32_t pocket : kPockets) armed.push_back({200 + pocket, pocket, nails, 60, kWearer});
    plan = PW::PlanPickup(Worn(rules, armed), kLying, gun, std::nullopt, 1);
    CHECK_MESSAGE(plan.refused == PW::PickupRefusal::NoSlot, "[pu-plan-weapon] no free slot of its kinds");
    // A stack with none held: whole into the first pocket.
    plan = PW::PlanPickup(Worn(rules, {}), kLying, nails, 60, 1);
    CHECK_MESSAGE(Spread(plan).slot == kPocket1, "[pu-plan-stack] into the first free pocket");
    CHECK(Spread(plan).merges.empty());
    // Into held stacks of the same item, by slot, each up to 60: 50 in pocket 2 takes 10, 55 in pocket 1 takes 5.
    const std::vector<PW::HeldEntry> some{{101, kPocket1 + 1, nails, 50, kWearer}, {102, kPocket1, nails, 55, kWearer}, {103, kPocket1 + 2, nails, 60, kWearer}};
    plan = PW::PlanPickup(Worn(rules, some), kLying, nails, 12, 1);
    CHECK(!plan.refused);
    REQUIRE_MESSAGE(Spread(plan).merges.size() == 2, "[pu-plan-stack] into two held stacks: " << Spread(plan).merges.size());
    CHECK_MESSAGE((Spread(plan).merges[0] == std::pair<K::EntityId, std::uint32_t>{102, 5}), "[pu-plan-stack] by slot, up to the stack");
    CHECK((Spread(plan).merges[1] == std::pair<K::EntityId, std::uint32_t>{101, 7}));
    CHECK_MESSAGE(Spread(plan).slot == 0, "[pu-plan-stack] all added: the box itself goes nowhere");
    CHECK(plan.left == 0);
    // More than fits in the stacks: the rest whole into the free pocket.
    plan = PW::PlanPickup(Worn(rules, some), kLying, nails, 40, 1);
    CHECK(Spread(plan).merges.size() == 2);
    CHECK_MESSAGE(Spread(plan).slot == kPocket1 + 3, "[pu-plan-stack] the rest into the free pocket");
    CHECK(plan.left == 0);
    REQUIRE(plan.effects.size() == 3);
    CHECK_MESSAGE((std::get<PW::MoveCount>(plan.effects[0]).from == kLying && std::get<PW::MoveCount>(plan.effects[1]).from == kLying &&
                   std::get<PW::PlaceItem>(plan.effects[2]).item == kLying),
                  "[pu-plan-effects] the merges, then the place, each naming the item");
    // Pockets full: what fits is added, the rest stays on the ground.
    const std::vector<PW::HeldEntry> full{{101, kPockets[0], nails, 50, kWearer}, {102, kPockets[1], nails, 60, kWearer}, {103, kPockets[2], nails, 60, kWearer},
                                          {104, kPockets[3], nails, 60, kWearer}, {105, kPockets[4], nails, 60, kWearer}, {106, kPockets[5], nails, 60, kWearer}};
    plan = PW::PlanPickup(Worn(rules, full), kLying, nails, 60, 1);
    CHECK(!plan.refused);
    CHECK(Spread(plan).merges.size() == 1);
    CHECK(Spread(plan).slot == 0);
    CHECK_MESSAGE(plan.left == 50, "[pu-plan-stack] the rest stays on the ground");
    // Nothing fits: refused.
    const std::vector<PW::HeldEntry> brim{{101, kPockets[0], nails, 60, kWearer}, {102, kPockets[1], nails, 60, kWearer}, {103, kPockets[2], nails, 60, kWearer},
                                          {104, kPockets[3], nails, 60, kWearer}, {105, kPockets[4], nails, 60, kWearer}, {106, kPockets[5], nails, 60, kWearer}};
    plan = PW::PlanPickup(Worn(rules, brim), kLying, nails, 60, 1);
    CHECK_MESSAGE(plan.refused == PW::PickupRefusal::NoRoom, "[pu-plan-stack] full: refused");
    CHECK(Spread(plan).merges.empty());
    // A stack of another item is not added to, even of the same calibre (a held weapon is not a stack either).
    PW::GameRules other = rules;
    sim::ItemDefinition slugs = other.items[nails.definition];
    slugs.id = "nail_slugs";
    other.items.push_back(slugs);
    const PW::Item slugItem{static_cast<std::uint32_t>(other.items.size() - 1)};
    const std::vector<PW::HeldEntry> mixed{{101, kPocket1, slugItem, 10, kWearer}};
    plan = PW::PlanPickup(Worn(other, mixed), kLying, nails, 5, 1);
    CHECK_MESSAGE(Spread(plan).merges.empty(), "[pu-plan-stack] only the same item's stacks, not the calibre's");
    CHECK(Spread(plan).slot == kPocket1 + 1);
}

TEST_CASE("world: pickups: PlanPickup through a tree: the character's slots first, then the worn containers in pre-order") {
    PW::GameRules rules = PW::GameRulesOf(*ShippedContent(), MatchTables(*ShippedContent(), Survival()), Training());
    const PW::Item gun{Definition("nailer_v2")};
    const PW::Item nails{Definition("nail_ammo")};
    const PW::Item pack{Definition("pack_basic")};
    constexpr std::uint32_t kBackpack = 7;
    constexpr K::EntityId kPack = 200;
    // The places: the character's ten slots, then the pack's eighteen (one deeper).
    const std::vector<PW::HeldEntry> worn{{kPack, kBackpack, pack, std::nullopt, kWearer}};
    const std::vector<PW::HeldPlace> places = Worn(rules, worn).Places();
    REQUIRE_MESSAGE(places.size() == 28, "[i4m-places] ten slots, then the pack's eighteen: " << places.size());
    CHECK_MESSAGE((places[9].holder == kWearer && places[9].slot == 10 && places[9].kind == "quick" && places[9].depth == 0), "[i4m-places] the character's slots first");
    CHECK_MESSAGE((places[10].holder == kPack && places[10].slot == 1 && places[10].kind == "pack" && places[10].depth == 1),
                  "[i4m-places] then the pack's slots, one deeper");
    // Pockets full of other things: the nails go into the pack's first slot.
    std::vector<PW::HeldEntry> held = worn;
    for (const std::uint32_t pocket : kPockets) held.push_back({300 + pocket, pocket, nails, 60, kWearer});
    PW::PickupPlan plan = PW::PlanPickup(Worn(rules, held), kLying, nails, 30, 1);
    CHECK_MESSAGE(!plan.refused, "[i4m-plan-pack] the pockets full: into the pack");
    CHECK_MESSAGE((Spread(plan).into == kPack && Spread(plan).slot == 1), "[i4m-plan-pack] the pack's first slot: " << Spread(plan).into << " " << Spread(plan).slot);
    // A weapon goes, the weapon slots and the pockets taken, into the pack too (its slots name "pack").
    held.push_back({400, kPrimary, gun, std::nullopt, kWearer});
    held.push_back({402, kSecondary, gun, std::nullopt, kWearer});
    plan = PW::PlanPickup(Worn(rules, held), kLying, gun, std::nullopt, 1);
    CHECK_MESSAGE((Spread(plan).into == kPack && Spread(plan).slot == 1), "[i4m-plan-pack] a weapon into the pack");
    // The pockets full: the pocket's stack is topped up, then the pack's stack takes the rest before a free pack slot.
    held.push_back({401, 3, nails, 20, kPack});
    held[1].count = 50;  // pocket 1 at 50
    plan = PW::PlanPickup(Worn(rules, held), kLying, nails, 30, 1);
    REQUIRE_MESSAGE(Spread(plan).merges.size() == 2, "[i4m-plan-merge] the pocket's stack, then the pack's: " << Spread(plan).merges.size());
    CHECK_MESSAGE((Spread(plan).merges[0] == std::pair<K::EntityId, std::uint32_t>{held[1].id, 10}), "[i4m-plan-merge] the pocket first");
    CHECK_MESSAGE((Spread(plan).merges[1] == std::pair<K::EntityId, std::uint32_t>{401, 20}), "[i4m-plan-merge] then the pack's stack");
    CHECK(Spread(plan).slot == 0);
    // Every place taken: refused.
    std::vector<PW::HeldEntry> brim = worn;
    for (const std::uint32_t pocket : kPockets) brim.push_back({300 + pocket, pocket, nails, 60, kWearer});
    for (std::uint32_t slot = 1; slot <= 18; ++slot) brim.push_back({500 + slot, slot, nails, 60, kPack});
    plan = PW::PlanPickup(Worn(rules, brim), kLying, nails, 10, 1);
    CHECK_MESSAGE(plan.refused == PW::PickupRefusal::NoRoom, "[i4m-plan-pack] the pack full too: refused");
    // Without a container the order is the character's slots alone (as before the tree).
    plan = PW::PlanPickup(Worn(rules, {}), kLying, nails, 10, 1);
    CHECK((Spread(plan).into == kWearer && Spread(plan).slot == kPocket1));
    // A free pocket comes before the pack's stack of the same item: the pack is reached only when the pockets are full.
    const std::vector<PW::HeldEntry> roomy{{kPack, kBackpack, pack, std::nullopt, kWearer}, {600, 1, nails, 30, kPack}};
    plan = PW::PlanPickup(Worn(rules, roomy), kLying, nails, 10, 1);
    CHECK_MESSAGE(Spread(plan).merges.empty(), "[i4m-plan-pockets-first] the pack's stack is not added to while a pocket is free");
    CHECK_MESSAGE((Spread(plan).into == kWearer && Spread(plan).slot == kPocket1), "[i4m-plan-pockets-first] into the first pocket");
    // A pack in a pocket is shut: neither its stack is added to nor its free slots used (pvp-pack-window declaration 1.1).
    std::vector<PW::HeldEntry> shut{{kPack, kPockets[0], pack, std::nullopt, kWearer}, {600, 1, nails, 30, kPack}};
    for (std::size_t i = 1; i < std::size(kPockets); ++i) shut.push_back({300 + kPockets[i], kPockets[i], nails, 60, kWearer});
    plan = PW::PlanPickup(Worn(rules, shut), kLying, nails, 10, 1);
    CHECK_MESSAGE(plan.refused == PW::PickupRefusal::NoRoom, "[pvp-pack-closed-pickup]");
}

TEST_CASE("world: pickups: PlanPickup skips a place an item's tree would go deeper than the most a tree may") {
    PW::GameRules rules = PW::GameRulesOf(*ShippedContent(), MatchTables(*ShippedContent(), Survival()), Training());
    // A pouch: a container that goes in a pack slot and holds pack slots (so pouches nest), the test's own data.
    sim::ItemDefinition pouch = rules.items[Definition("pack_basic")];
    pouch.id = "pouch";
    pouch.slots = {"pack"};
    pouch.container = {sim::EquipmentSlot{"p1", "pack"}};
    rules.items.push_back(pouch);
    const PW::Item pouchItem{static_cast<std::uint32_t>(rules.items.size() - 1)};
    const PW::Item pack{Definition("pack_basic")};
    // A pack, then a chain of pouches each in the one before: the last pouch's slot is at depth 2 + chain.
    std::vector<PW::HeldEntry> held{{100, 7, pack, std::nullopt, kWearer}};
    K::EntityId in = 100;
    for (K::EntityId id = 101; id <= 106; ++id) {
        held.push_back({id, 1, pouchItem, std::nullopt, in});
        in = id;
    }
    // Places free: pack slots 2..18 (depth 2) and the last pouch's p1 (depth 8). A tree of height 1 takes the pack's slot 2.
    PW::PickupPlan plan = PW::PlanPickup(Worn(rules, held), kLying, pouchItem, std::nullopt, 1);
    CHECK((Spread(plan).into == 100 && Spread(plan).slot == 2));
    // Fill the pack's other slots: only depth 8 is left; height 1 fits, height 2 does not.
    const PW::Item nails{Definition("nail_ammo")};
    for (std::uint32_t slot = 2; slot <= 18; ++slot) held.push_back({200 + slot, slot, nails, 60, 100});
    plan = PW::PlanPickup(Worn(rules, held), kLying, pouchItem, std::nullopt, 1);
    CHECK_MESSAGE((Spread(plan).into == 106 && Spread(plan).slot == 1), "[i4m-plan-depth] depth 8 takes a tree of height 1");
    plan = PW::PlanPickup(Worn(rules, held), kLying, pouchItem, std::nullopt, 2);
    CHECK_MESSAGE(plan.refused == PW::PickupRefusal::NoSlot, "[i4m-plan-depth] a tree of height 2 would go to depth 9");
}

TEST_CASE("world: pickups: two players at one gun in one step: the smaller id has it; at one box: what each takes adds up to the box") {
    PickupMatch match;
    const K::EntityId gun = PointItem(match.World(), kGunPoint);
    const K::EntityId first = match.AddPlayer({6.0F, 0.0F, 4.6F}, 0.0F, {});
    const K::EntityId second = match.AddPlayer({7.0F, 0.0F, 4.6F}, 0.0F, {});
    match.Run(2);
    const Math::Vec3 top = TopOf(match.World(), gun);
    match.Step({{first, top}, {second, top}});
    REQUIRE(match.World().Get<PW::ItemIn>(gun) != nullptr);
    CHECK_MESSAGE(match.World().Get<PW::ItemIn>(gun)->holder == first, "[pu-same-step-two-players] the smaller id has it");
    CHECK_MESSAGE(match.World().Get<PW::HeldItems>(second) == nullptr, "[pu-same-step-two-players] the other has nothing");
    CHECK(match.World().Get<PW::ActiveItem>(second)->slot == 0);
    // A box: the third player has room for 20 only (its first pocket holds 40, the others are full), the fourth for all.
    const K::EntityId box = PointItem(match.World(), kAmmoPointB);
    const K::EntityId third = match.AddPlayer({7.4F, 0.0F, 4.0F}, 0.0F, {{"nail_ammo", "pocket_1", 0, 40},
                                                                  {"nail_ammo", "pocket_2", 0, 60},
                                                                  {"nail_ammo", "pocket_3", 0, 60},
                                                                  {"nail_ammo", "pocket_4", 0, 60},
                                                                  {"nail_ammo", "pocket_5", 0, 60},
                                                                  {"nail_ammo", "pocket_6", 0, 60}});
    const K::EntityId fourth = match.AddPlayer({7.9F, 0.0F, 4.1F}, 0.0F, {});
    match.Run(2);
    const Math::Vec3 boxTop = TopOf(match.World(), box);
    match.Step({{third, boxTop}, {fourth, boxTop}});
    CHECK_MESSAGE(CountOf(match.World(), match.InSlot(third, kPocket1)) == 60, "[pu-same-step-two-players] the first fills its pocket");
    const K::EntityId taken = match.InSlot(fourth, kPocket1);
    REQUIRE_MESSAGE(taken == box, "[pu-same-step-two-players] the second takes the rest: the box itself");
    CHECK_MESSAGE(CountOf(match.World(), box) == 40, "[pu-same-step-two-players] 20 + 40 = 60");
}

TEST_CASE("world: pickups: a point places again its respawn time after its item left; part of a box taken is not leaving; no respawn, once") {
    PickupMatch match;
    const K::EntityId first = PointItem(match.World(), kAmmoPointA);
    REQUIRE_MESSAGE(first != 0, "[pu-respawn] the point holds its item while it lies there");
    const K::EntityId player = match.AddPlayer({7.0F, 0.0F, 4.0F}, 0.0F, {});
    match.Run(2);
    match.PickAt(player, first);
    REQUIRE(match.World().Get<PW::ItemIn>(first) != nullptr);
    CHECK(PointItem(match.World(), kAmmoPointA) == 0);
    match.Run(60 * 14);
    CHECK_MESSAGE(PointItem(match.World(), kAmmoPointA) == 0, "[pu-respawn] not before its 15 s");
    match.Run(60 * 2);
    const K::EntityId again = PointItem(match.World(), kAmmoPointA);
    REQUIRE_MESSAGE(again != 0, "[pu-respawn] placed again after 15 s");
    CHECK(again != first);
    CHECK_MESSAGE(CountOf(match.World(), again) == 60, "[pu-respawn] as the content says");
    // Part of it taken (the player's pockets: 55 in the first, the others full: room for 5): it stays the point's,
    // nothing more is placed.
    match.World().GetMut<PW::Stack>(first)->count = 55;
    Equip(match.World(), player, match.nextItem, {{"nail_ammo", "pocket_2", 0, 60}, {"nail_ammo", "pocket_3", 0, 60}, {"nail_ammo", "pocket_4", 0, 60},
                                                   {"nail_ammo", "pocket_5", 0, 60}, {"nail_ammo", "pocket_6", 0, 60}});
    match.PickAt(player, again);
    CHECK(CountOf(match.World(), again) == 55);
    match.Run(60 * 16);
    CHECK_MESSAGE(PointItem(match.World(), kAmmoPointA) == again, "[pu-respawn] part taken is not leaving");
    // A point without a respawn places once.
    match.World().GetMut<PW::PickupPoint>(kGunPoint)->respawn.reset();
    const K::EntityId gun = PointItem(match.World(), kGunPoint);
    REQUIRE_MESSAGE(gun != 0, "[pu-respawn] the gun's point holds its item while it lies there");
    match.World().GetMut<PW::PlayerBody>(player)->feet = {6.5F, 0.0F, 4.5F};
    match.Run(1);
    match.PickAt(player, gun);
    REQUIRE(match.World().Get<PW::ItemIn>(gun) != nullptr);
    match.Run(60 * 32);
    CHECK_MESSAGE(PointItem(match.World(), kGunPoint) == 0, "[pu-respawn] without a respawn: once a match");
}

TEST_CASE("world: pickups: a pickup point's data is checked") {
    const PW::GameRules rules = PW::GameRulesOf(*ShippedContent(), MatchTables(*ShippedContent(), Survival()), Training());
    const PW::SceneTables content{PW::TablesOf(rules), rules.loot, rules.monsterSpawns, {}, {}, rules.characters.kinds};
    const auto scene = [](const std::string& data) {
        return R"({"version": 1, "id": "s", "objects": [{"id": 201, "set": "pickups", "data": )" + data + "}]}";
    };
    const std::string good = R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo", "count": 60}, "respawn": {"seconds": 15}})";
    std::string error;
    REQUIRE_MESSAGE(PW::ParseScene(scene(good), PW::SceneKinds(), content, error).has_value(), error);
    CHECK(PW::ParseScene(scene(R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nailer_v2", "rounds": 0}})"), PW::SceneKinds(), content, error)
              .has_value());
    const std::vector<std::pair<std::string, std::string>> refused{
        {R"({"at": [1, 0, 1], "yaw": 0})", "missing member content"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "rifle", "count": 1}})", "no item's id"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo", "count": 60, "table": "t"}})", "table"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo"}})", "content.count is missing"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo", "count": 0}})", "count is not from 1"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo", "count": 61}})", "count is not from 1"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo", "count": 6, "rounds": 1}})", "rounds for an item without a magazine"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nailer_v2"}})", "content.rounds is missing"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nailer_v2", "rounds": 13}})", "more rounds than the magazine holds"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nailer_v2", "rounds": 1, "count": 1}})", "count for an item that does not stack"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nailer_v2", "rounds": 1, "count": 0}})", "count for an item that does not stack"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo", "count": 6, "rounds": 0}})", "rounds for an item without a magazine"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo", "count": 1}, "respawn": {"seconds": 0}})", "respawn.seconds"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo", "count": 1}, "respawn": {"seconds": 1, "times": 2}})", "times"},
        {R"({"at": [1, 0], "yaw": 0, "content": {"item": "nail_ammo", "count": 1}})", "at"},
        {R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "nail_ammo", "count": 1}, "reach": 2})", "reach"},
    };
    for (const auto& [data, named] : refused) {
        CAPTURE(data);
        CHECK_FALSE_MESSAGE(PW::ParseScene(scene(data), PW::SceneKinds(), content, error).has_value(), "[pu-read-point] " << data);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pu-read-point] " << error << " names " << named);
    }
}

TEST_CASE("world: pickups: a Match and two Clients: the items on the ground and their counts are seen before the start") {
    Session session(2, 4, Training(), ShippedContent(), {1, 2}, 60, std::nullopt, nullptr, Survival(), {}, {});
    session.Frames(90);
    REQUIRE(session.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Waiting);
    const K::EntityId box = PointItem(session.Match(), kAmmoPointA);
    REQUIRE(box != 0);
    for (std::size_t i = 0; i < 2; ++i) {
        K::World& client = session.Client(i);
        CAPTURE(i);
        CHECK_MESSAGE(client.Keys<PW::OnGround>().size() == session.Match().Keys<PW::PickupPoint>().size(),
                      "[pu-visible-before-start] every point's item on the ground");
        REQUIRE_MESSAGE(client.Get<PW::Stack>(box) != nullptr, "[pu-visible-before-start] a box's count is no one's: seen");
        CHECK_MESSAGE(client.Get<PW::Stack>(box)->count == 60, "[pu-visible-before-start] a box's count is no one's: seen");
        CHECK_MESSAGE(client.Get<PW::Magazine>(PointItem(session.Match(), kGunPoint)) == nullptr,
                      "[pu-visible-before-start] a gun's magazine on the ground is not seen");
    }
}

TEST_CASE("world: pickups: a Match and two Clients: a pickup reaches both as one change; a Client makes no item") {
    Session session(2, 4, Training(), ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {});
    session.Frames(60);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0);
    const K::EntityId gun = PointItem(session.Match(), kGunPoint);
    REQUIRE(gun != 0);
    // The Match stands the player before the gun; the Client follows.
    session.Match().GetMut<PW::PlayerBody>(player)->feet = {6.5F, 0.0F, 4.5F};
    session.Frames(30);
    const auto [yaw, pitch] = Aim(session.Match(), *session.Match().Get<PW::PlayerBody>(player), TopOf(session.Match(), gun));
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = yaw;
    look.pitch = pitch;
    // Each Client's items: never one it made, each held or on the ground, never both (checked every frame).
    const auto check = [&] {
        for (std::size_t i = 0; i < 2; ++i) {
            K::World& client = session.Client(i);
            for (const K::EntityId id : client.Keys<PW::Item>()) {
                const bool held = client.Get<PW::ItemIn>(id) != nullptr;
                const bool lying = client.Get<PW::OnGround>(id) != nullptr;
                CHECK_MESSAGE(held != lying, "[pu-client-never-spawns] client " << i << " item " << id << " held " << held << " lying " << lying);
                CHECK_MESSAGE(session.Match().Get<PW::Item>(id) != nullptr, "[pu-client-never-spawns] client " << i << " has " << id << " the Match has not");
            }
        }
    };
    session.Frames(10, {look, std::nullopt});
    // The own Client predicts (it has the rollback strategy) through the step of the pickup.
    REQUIRE(session.Client(0).Resource<GYO::Engine::Rollback::RollbackRuntime>() != nullptr);
    CHECK(session.Client(0).Get<PW::ActiveItem>(player)->slot == 0);
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    // E in one step only (the net repeats the slot in later messages: the Match uses it once).
    session.Frame({press, std::nullopt});
    for (int i = 0; i < 40; ++i) {
        session.Frame({look, std::nullopt});
        check();
    }
    REQUIRE_MESSAGE(session.Match().Get<PW::ItemIn>(gun) != nullptr, "the Match: picked up");
    CHECK(session.Match().Get<PW::ItemIn>(gun)->holder == player);
    for (std::size_t i = 0; i < 2; ++i) {
        K::World& client = session.Client(i);
        CAPTURE(i);
        REQUIRE(client.Get<PW::ItemIn>(gun) != nullptr);
        CHECK_MESSAGE(client.Get<PW::ItemIn>(gun)->holder == player, "[pu-client-never-spawns] the pickup reaches the Client");
        CHECK(client.Get<PW::OnGround>(gun) == nullptr);
        CHECK(client.Keys<PW::Item>().size() == session.Match().Keys<PW::Item>().size());
    }
    CHECK_MESSAGE(session.Client(0).Get<PW::ActiveItem>(player)->slot == kPrimary,
                  "[pu-rollback-across-pickup] the own Client's ActiveItem comes to the Match's");
    // The pickup's tick (its sound's): the Match writes it, both Clients have the same.
    const std::uint64_t picked = session.Match().Get<PW::PickupRecord>(player)->tick;
    REQUIRE(picked != 0U);
    for (std::size_t i = 0; i < 2; ++i) {
        const PW::PickupRecord* record = session.Client(i).Get<PW::PickupRecord>(player);
        REQUIRE_MESSAGE(record != nullptr, "[pickup-record-public] client " << i << " has the record");
        CHECK_MESSAGE(record->tick == picked, "[pickup-record-public] client " << i);
    }
}

// v8-arch-gyo2-unarmed-punch-review-fixes: the change a pickup begins, as the own Client sees it frame by frame. Only the
// Match picks up; the Client is told of the change (ActiveItem) and of the item in its slot (ItemIn). Were it told of the
// change before the item, its own SwitchWeapons would find the slot empty and end the change where it began: here such
// a step back (a change to the gun, then none, the gun not in hand yet) is looked for.
TEST_CASE("world: pickups: a Match and two Clients: the own Client never sees the change a pickup begins ended before the gun is in hand") {
    Session session(2, 4, Training(), ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {});
    session.Frames(60);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0);
    const K::EntityId gun = PointItem(session.Match(), kGunPoint);
    REQUIRE(gun != 0);
    session.Match().GetMut<PW::PlayerBody>(player)->feet = {6.5F, 0.0F, 4.5F};
    session.Frames(30);
    const auto [yaw, pitch] = Aim(session.Match(), *session.Match().Get<PW::PlayerBody>(player), TopOf(session.Match(), gun));
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = yaw;
    look.pitch = pitch;
    session.Frames(10, {look, std::nullopt});
    REQUIRE(session.Client(0).Get<PW::ActiveItem>(player)->slot == 0);
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    session.Frame({press, std::nullopt});
    std::string seen;
    bool changing = false;
    int ended = 0;
    for (int i = 0; i < 60; ++i) {
        session.Frame({look, std::nullopt});
        const PW::ActiveItem now = *session.Client(0).Get<PW::ActiveItem>(player);
        seen += "{" + std::to_string(now.slot) + "," + std::to_string(now.target) + "," + std::to_string(now.since) + "," +
                std::to_string(now.readyTick) + "," + (session.Client(0).Get<PW::ItemIn>(gun) != nullptr ? "in" : "-") + "} ";
        if (now.target == kPrimary && now.slot == 0) changing = true;
        if (changing && now.slot == 0 && now.target == 0) ++ended;
        if (now.slot == kPrimary) changing = false;
    }
    REQUIRE_MESSAGE(session.Client(0).Get<PW::ActiveItem>(player)->slot == kPrimary, seen);
    CHECK_MESSAGE(ended == 0, "[pu-client-change-kept] frames the change was seen ended before the gun was in hand: " << ended << "; " << seen);
}

TEST_CASE("world: pickups: a Match and two Clients: a pickup changes the body's set from the default weapon's to the Nailer's at both ends") {
    Session session(2, 4, Training(), ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {});
    session.Frames(60);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0);
    const K::EntityId gun = PointItem(session.Match(), kGunPoint);
    REQUIRE(gun != 0);
    session.Match().GetMut<PW::PlayerBody>(player)->feet = {6.5F, 0.0F, 4.5F};
    session.Frames(30);
    const auto [yaw, pitch] = Aim(session.Match(), *session.Match().Get<PW::PlayerBody>(player), TopOf(session.Match(), gun));
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = yaw;
    look.pitch = pitch;
    // The set the body plays (HoldingOf the weapon in hand: the default weapon's in empty hands), as a World knows it.
    const auto holding = [player](K::World& world) {
        const std::optional<PW::Wielded> wielded = PW::WieldedOf(world, player);
        return PW::HoldingOf(wielded ? std::optional<std::uint32_t>{wielded->weapon} : std::nullopt);
    };
    const PW::GameRules shipped = PW::GameRulesOf(*ShippedContent(), MatchTables(*ShippedContent(), Survival()), Training());
    const std::uint32_t nailer = PW::HoldingOf(shipped.items[Definition("nailer_v2")].weapon);
    const std::uint32_t fists = PW::HoldingOf(shipped.defaultWeapon);
    REQUIRE(nailer != 0U);
    REQUIRE(fists != 0U);
    REQUIRE(fists != nailer);
    session.Frames(10, {look, std::nullopt});
    CHECK_MESSAGE(holding(session.Match()) == fists, "[tp-pickup-set] empty hands: the default weapon's");
    CHECK_MESSAGE(holding(session.Client(1)) == fists, "[tp-pickup-set] empty hands: the default weapon's");
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    session.Frame({press, std::nullopt});
    // The other Client: the default weapon's set until the pickup reaches it, then the Nailer's; never back, never another.
    bool changed = false;
    for (int i = 0; i < 40; ++i) {
        session.Frame({look, std::nullopt});
        const std::uint32_t seen = holding(session.Client(1));
        CHECK_MESSAGE((seen == fists || seen == nailer), "[tp-pickup-set] the default weapon's set or the Nailer's: " << seen);
        CHECK_MESSAGE(!(changed && seen == fists), "[tp-pickup-set] once changed it stays");
        changed = changed || seen == nailer;
    }
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        CHECK_MESSAGE(holding(session.Client(i)) == nailer, "[tp-pickup-set] the Nailer's set at the Client");
    }
    CHECK_MESSAGE(holding(session.Match()) == nailer, "[tp-pickup-set] the Nailer's set at the Match");
}

TEST_CASE("world: pickups: a Local World (the single player's survival) places the points' items, and its own player picks one up") {
    O::ProductDescription description;
    description.name = "pvp-solo";
    ReadShippedMaps(description);
    description.worlds.push_back(Stepped(PW::LocalWorld({.content = ShippedContent(), .arena = Training(), .localUser = 9, .spawn = 0})));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    K::World& world = GameWorld(*product);
    for (int i = 0; i < 4; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId gun = PointItem(world, kGunPoint);
    REQUIRE_MESSAGE(gun != 0, "[pvp-map-is-map] a Local World places the points' items too");
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    world.GetMut<PW::PlayerBody>(player)->feet = {6.5F, 0.0F, 4.5F};
    const auto [yaw, pitch] = Aim(world, *world.Get<PW::PlayerBody>(player), TopOf(world, gun));
    for (int i = 0; i < 12; ++i) {
        PW::PlayerInput input;
        input.present = 1;
        input.Hold(PW::kHoldReady, true);
        input.yaw = yaw;
        input.pitch = pitch;
        if (i == 6) input.Press(PW::kPressInteract, true);
        world.Insert(player, input);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    REQUIRE_MESSAGE(world.Get<PW::ItemIn>(gun) != nullptr, "[pu-local-pickup] the Local World is the authority: E picks it up");
    CHECK(world.Get<PW::ItemIn>(gun)->holder == player);
    CHECK(world.Get<PW::ActiveItem>(player)->target == kPrimary);
    CHECK_MESSAGE(world.Get<PW::PickupRecord>(player)->tick != 0U, "[pickup-record-local] the Local World writes the pickup's tick");
    // The change it began goes on to the end at the Local World too: the gun in hand (the default weapon's hide and the
    // gun's draw are within a second).
    const std::uint64_t until = TickOf(world) + sim::TicksFor(1.0, static_cast<std::uint64_t>(kStep));
    while (TickOf(world) < until) REQUIRE(static_cast<bool>(product->RunFrame()));
    CHECK_MESSAGE(world.Get<PW::ActiveItem>(player)->slot == kPrimary, "[pu-local-pickup] the gun in hand once the change ends");
}

TEST_CASE("world: pickups: a Match and a Client: one E over the net acts once, though the net repeats it") {
    // E at the door (a replayed E would turn it back): the input of one step reaches the Match in several messages.
    constexpr K::EntityId door = PW::SceneEntity(1);
    Session session(1, 4, Training(), ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {});
    session.Frames(60);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0);
    session.Match().GetMut<PW::PlayerBody>(player)->feet = {14.5F, 0.0F, 3.5F};
    session.Frames(30);
    PW::PlayerInput look;
    look.present = 1;
    session.Frames(10, {look});
    REQUIRE(session.Match().Get<PW::OnOffState>(door)->on == 0);
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    session.Frame({press});
    session.Frames(40, {look});
    CHECK_MESSAGE(session.Match().Get<PW::OnOffState>(door)->on == 1, "[pu-input-replay] one E turns the door once (twice would shut it)");
    std::uint64_t duplicates = 0;
    for (const K::EntityId id : session.Match().Keys<N::PeerInput<PW::PlayerInput>>()) {
        duplicates += session.Match().Get<N::PeerInput<PW::PlayerInput>>(id)->counts.duplicates;
    }
    CHECK_MESSAGE(duplicates > 0, "[pu-input-replay] the net did repeat the slots (each kept once)");
}

// Conservation (inventory-i2 declaration 7.1, inventory-i4-move declaration 7.2, [pu-conservation]): a Match and two
// Clients play a seeded random sequence -- walking, looking, E, firing, reloading, and requests to move, split and drop
// what each carries (two packs lie on the ground from the start) -- with the points coming back fast, and every step the
// Match's items are where they may be and the rounds (nails and rifle rounds) add up. (A Client leaving is not played: what its player held is the disconnect
// batch's, #406, v8-arch-gyo2-i1-gap1-deferred.)
TEST_CASE("world: pickups: conservation over a random play: each item in one place, slots its kinds, stacks in range, nails adding up") {
    Session session(2, 4, Training(), ShippedContent(), {}, 60, std::nullopt, nullptr, Survival(), {}, {}, &WithItemDriver);
    session.Frames(60);
    K::World& match = session.Match();
    // Two packs on the ground, placed as a point places an item.
    const std::uint32_t packDefinition = Definition("pack_basic");
    const std::vector<K::EntityId> packs{6'950'001, 6'950'002};
    match.Insert(packs[0], PW::Item{packDefinition});
    match.Insert(packs[0], PW::OnGround{{6.2F, 0.0F, 5.2F}, 0.0F});
    match.Insert(packs[1], PW::Item{packDefinition});
    match.Insert(packs[1], PW::OnGround{{7.8F, 0.0F, 4.6F}, 0.0F});
    // Every point of the scene (the Nailer and nails, the AK and rifle rounds): what the points place is all there is.
    const std::vector<K::EntityId> points = match.Keys<PW::PickupPoint>();
    REQUIRE(points.size() >= 3);
    for (const K::EntityId point : points) match.GetMut<PW::PickupPoint>(point)->respawn = PW::PickupRespawn{0.5};
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    // Nails the points have placed (a gun's magazine counts), by the item each placed.
    std::set<K::EntityId> placed;
    std::uint64_t placedRounds = 0;
    std::map<K::EntityId, std::uint64_t> shotsBefore;
    const auto rounds = [&](const K::EntityId id) -> std::uint64_t {
        std::uint64_t n = 0;
        if (const PW::Stack* stack = match.Get<PW::Stack>(id)) n += stack->count;
        if (const PW::Magazine* magazine = match.Get<PW::Magazine>(id)) n += magazine->rounds;
        return n;
    };
    const auto note = [&] {
        for (const K::EntityId point : points) {
            const K::EntityId item = match.Get<PW::PickupSlot>(point)->item;
            if (item != 0 && placed.insert(item).second) placedRounds += rounds(item);
        }
    };
    // The nails fired so far: a shot of a weapon with a magazine takes one; an empty-handed player's shot is its default
    // weapon's (the fists), which takes none. A frame is one step, and the shots of a step are the weapon's the player
    // held before it (a pickup in the step comes after the shot).
    std::uint64_t firedRounds = 0;
    // A respawn fills the magazines without taking nails from the pockets (the core PvP's rule, inventory-i1): the nails
    // it adds are counted as placed. Each player's lives, its weapons' magazines, its shots and whether the weapon in its
    // hand has a magazine, as of the last frame.
    struct Seen {
        std::uint32_t lives = 0;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> magazines;  // rounds, capacity
        std::uint32_t shots = 0;
        bool magazineInHand = false;
    };
    std::map<K::EntityId, Seen> seen;
    const auto watch = [&] {
        for (const K::EntityId id : match.Keys<PW::PlayerCombat>()) {
            Seen now;
            now.lives = match.Get<PW::PlayerCombat>(id)->lives;
            now.shots = match.Get<PW::PlayerCombat>(id)->shots;
            const std::optional<PW::Wielded> inHand = PW::WieldedOf(match, id);
            now.magazineInHand = inHand && inHand->rules.magazine;
            if (const PW::HeldItems* held = match.Get<PW::HeldItems>(id)) {
                for (const K::EntityId item : *held) {
                    const PW::Magazine* magazine = match.Get<PW::Magazine>(item);
                    const sim::WeaponRules* weapon = PW::BaseWeaponRules(rules, *match.Get<PW::Item>(item));
                    if (magazine != nullptr && weapon != nullptr && weapon->magazine) now.magazines.emplace_back(magazine->rounds, weapon->magazine->capacity);
                }
            }
            if (const auto before = seen.find(id); before != seen.end()) {
                if (now.lives > before->second.lives) {
                    for (const auto& [loadedRounds, magazineCapacity] : before->second.magazines) placedRounds += magazineCapacity - loadedRounds;
                }
                if (before->second.magazineInHand) firedRounds += now.shots - before->second.shots;
            }
            seen[id] = std::move(now);
        }
    };
    note();
    watch();
    placed.insert(packs.begin(), packs.end());
    // The items of a player's tree, and the outermost holder of an item (a player, or what lies on the ground).
    const auto treeOf = [&match](const K::EntityId player) {
        std::vector<K::EntityId> tree;
        for (std::vector<K::EntityId> level{player}; !level.empty();) {
            std::vector<K::EntityId> inner;
            for (const K::EntityId at : level) {
                if (const PW::HeldItems* list = match.Get<PW::HeldItems>(at)) inner.insert(inner.end(), list->begin(), list->end());
            }
            std::sort(inner.begin(), inner.end());
            tree.insert(tree.end(), inner.begin(), inner.end());
            level = std::move(inner);
        }
        return tree;
    };
    std::uint64_t requestNumber = 0;
    std::set<std::pair<K::EntityId, std::uint32_t>> packsCarried;  // the slots of the players' own a pack was in, not worn
    std::size_t fullCarried = 0;  // the steps one there had items in it
    // The engine's own output (the standard fixes it), not a distribution (each library has its own).
    // The seed is one whose play comes to a pack carried with items in it, checked at the end (not every seed's does).
    std::mt19937 random(20261205U);
    const auto unit = [&random] { return static_cast<float>(random() >> 8U) / 16777216.0F; };
    std::set<K::EntityId> lastPresent;
    std::set<K::EntityId> stacked;
    const std::vector<Math::Vec3> spots{{6.5F, 0.0F, 4.5F}, {7.0F, 0.0F, 4.0F}, {7.4F, 0.0F, 4.0F}, {6.0F, 0.0F, 4.6F}};
    for (int frame = 0; frame < 900; ++frame) {
        std::vector<std::optional<PW::PlayerInput>> inputs(2);
        for (std::size_t i = 0; i < 2; ++i) {
            const K::EntityId player = PlayerOf(match, i + 1);
            if (player == 0) continue;
            if (frame % 45 == static_cast<int>(i) * 20) {
                match.GetMut<PW::PlayerBody>(player)->feet = spots[static_cast<std::size_t>(unit() * spots.size()) % spots.size()];
            }
            const std::vector<K::EntityId> lying = match.Keys<PW::OnGround>();
            Math::Vec3 at{7.0F, 0.0F, 5.2F};
            const K::EntityId aimed = lying.empty() ? 0 : lying[static_cast<std::size_t>(unit() * lying.size()) % lying.size()];
            if (aimed != 0) at = TopOf(match, aimed);
            const auto [yaw, pitch] = Aim(match, *match.Get<PW::PlayerBody>(player), at);
            PW::PlayerInput input;
            input.present = 1;
            input.yaw = yaw;
            input.pitch = pitch;
            const float roll = unit();
            // As a Client asks: at a pack E, or E as held (it is only picked up so), in turn, each player at a pace of its
            // own: both do either in one step, and one each. At any other item E.
            const bool held = std::ranges::find(packs, aimed) != packs.end() && frame / static_cast<int>(i + 1) % 2 != 0;
            if (roll < 0.25F) input.Press(held ? PW::kPressPickUp : PW::kPressInteract, true);
            else if (roll < 0.35F) input.Press(PW::kPressFire, true);
            else if (roll < 0.40F) input.Press(PW::kPressReload, true);
            inputs[i] = input;
            // A request on its own tree now and then: a move, a split or a drop of one of its items (now and then
            // another's), into itself or one of its containers (now and then another's), any slot, any count. While
            // it searches a pack (E at one: inventory-i4-search), now and then one of the pack's items (revealed or
            // not), and now and then into the pack.
            if (unit() < 0.3F) {
                const std::vector<K::EntityId> own = treeOf(player);
                const std::vector<K::EntityId> all = match.Keys<PW::Item>();
                const K::EntityId searching = match.Get<PW::Searching>(player)->holder;
                const std::vector<K::EntityId> searched = searching != 0 ? treeOf(searching) : std::vector<K::EntityId>{};
                const bool reachOut = unit() < 0.1F || own.empty();
                const bool fromSearched = !searched.empty() && unit() < 0.5F;
                const std::vector<K::EntityId>& from = fromSearched ? searched : reachOut ? all : own;
                if (from.empty()) continue;
                PW::ItemOp op;
                op.item = from[static_cast<std::size_t>(unit() * from.size()) % from.size()];
                const float kind = unit();
                op.kind = kind < 0.4F ? PW::ItemOpKind::Move : kind < 0.65F ? PW::ItemOpKind::Split : kind < 0.8F ? PW::ItemOpKind::Stow : PW::ItemOpKind::Drop;
                std::vector<K::EntityId> holders{player};
                for (const K::EntityId id : own) {
                    if (!rules.items[match.Get<PW::Item>(id)->definition].container.empty()) holders.push_back(id);
                }
                if (unit() < 0.05F) holders.assign(packs.begin(), packs.end());
                if (searching != 0 && unit() < 0.2F) holders.assign(1, searching);
                op.holder = holders[static_cast<std::size_t>(unit() * holders.size()) % holders.size()];
                op.slot = 1 + static_cast<std::uint32_t>(unit() * 7.0F) % 7;
                op.count = 1 + static_cast<std::uint32_t>(unit() * 60.0F) % 60;
                // Half of the stows of the whole item.
                if (op.kind == PW::ItemOpKind::Stow && op.count % 2 != 0) op.count = 0;
                match.ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{i + 1, 0, ++requestNumber, op});
            }
        }
        session.Frame(inputs);
        note();
        watch();
        // Each step: (a) each item held or on the ground; (b) no two in a slot, each in a slot of its holder's list
        // and of its kinds, its holder there; (g) no item inside itself, no tree deeper than kMaxCarriedDepth;
        // (e) stacks from 1 to the item's stack; (c) the nails add up.
        // (d) An item comes only from a point or a split (a stack) and goes only as a stack (merged away or emptied).
        std::set<K::EntityId> present;
        for (const K::EntityId id : match.Keys<PW::Item>()) {
            if (!placed.contains(id)) {
                REQUIRE_MESSAGE(match.Get<PW::Stack>(id) != nullptr, "[pu-conservation] (d) an item neither placed nor split, frame " << frame << ": " << id);
                placed.insert(id);  // a split: the rounds it holds came from its stack
            }
            present.insert(id);
        }
        for (const K::EntityId id : lastPresent) {
            if (!present.contains(id)) REQUIRE_MESSAGE(stacked.contains(id), "[pu-conservation] (d) a weapon went, frame " << frame << ": " << id);
        }
        lastPresent = present;
        stacked.clear();
        for (const K::EntityId id : present) {
            if (match.Get<PW::Stack>(id) != nullptr) stacked.insert(id);
        }
        std::set<std::pair<K::EntityId, std::uint32_t>> slots;
        std::uint64_t now = 0;
        for (const K::EntityId id : match.Keys<PW::Item>()) {
            const PW::ItemIn* in = match.Get<PW::ItemIn>(id);
            const bool lying = match.Get<PW::OnGround>(id) != nullptr;
            REQUIRE_MESSAGE(((in != nullptr) != lying), "[pu-conservation] (a) frame " << frame << " item " << id);
            if (in != nullptr) {
                REQUIRE_MESSAGE(slots.insert({in->holder, in->slot}).second, "[pu-conservation] (b) two in one slot, frame " << frame);
                const PW::Item* holderItem = match.Get<PW::Item>(in->holder);
                // A holder is an item, a player or a corpse (a dead player's items on the training ground: its slots are
                // its character's, the players').
                REQUIRE_MESSAGE((holderItem != nullptr || match.Get<PW::Owner>(in->holder) != nullptr || match.Get<PW::Corpse>(in->holder) != nullptr),
                                "[pu-conservation] (b) no such holder, frame " << frame);
                const std::vector<sim::EquipmentSlot>& list = holderItem != nullptr ? rules.items[holderItem->definition].container : rules.characters.Player().equipmentSlots;
                REQUIRE(in->slot >= 1);
                REQUIRE(in->slot <= list.size());
                const auto& kinds = rules.items[match.Get<PW::Item>(id)->definition].slots;
                REQUIRE_MESSAGE(std::find(kinds.begin(), kinds.end(), list[in->slot - 1].kind) != kinds.end(),
                                "[pu-conservation] (b) a slot not of its kinds, frame " << frame);
                // No pack is in another (pvp-pack-rules declaration 9); one not worn may have items in it (10).
                const bool aPack = std::find(packs.begin(), packs.end(), id) != packs.end();
                REQUIRE_MESSAGE((holderItem == nullptr || !aPack), "[pvp-pack-not-nested] frame " << frame);
                if (aPack && !list[in->slot - 1].wear) {
                    packsCarried.insert({id, in->slot});
                    const PW::HeldItems* inside = match.Get<PW::HeldItems>(id);
                    fullCarried += inside != nullptr && !inside->empty() ? 1 : 0;
                }
                std::uint32_t depth = 1;
                for (const PW::ItemIn* up = in; match.Get<PW::Item>(up->holder) != nullptr; up = match.Get<PW::ItemIn>(up->holder)) {
                    REQUIRE_MESSAGE(up->holder != id, "[pu-conservation] (g) an item inside itself, frame " << frame);
                    ++depth;
                    REQUIRE_MESSAGE(depth <= PW::kMaxCarriedDepth, "[pu-conservation] (g) too deep, frame " << frame);
                    if (match.Get<PW::ItemIn>(up->holder) == nullptr) break;  // a container on the ground
                }
            }
            if (const PW::Stack* stack = match.Get<PW::Stack>(id)) {
                REQUIRE_MESSAGE(stack->count <= *rules.items[match.Get<PW::Item>(id)->definition].stack, "[pu-conservation] (e) frame " << frame);
            }
            now += rounds(id);
        }
        const std::uint64_t shots = firedRounds;
        REQUIRE_MESSAGE(now + shots == placedRounds, "[pu-conservation] (c) frame " << frame << ": " << now << " + " << shots << " vs " << placedRounds);
    }
    // Something happened: items were picked up and points placed again; the requests moved, split and dropped.
    CHECK_MESSAGE(placed.size() > points.size(), "[pu-conservation] the points placed again: " << placed.size());
    const std::vector<PW::ItemRequestResult>& results = match.Resource<ItemDriver>()->results;
    const auto done = std::count_if(results.begin(), results.end(), [](const PW::ItemRequestResult& r) { return !r.refused; });
    MESSAGE("packs carried in " << packsCarried.size() << " slots, full " << fullCarried << " steps");
    CHECK_MESSAGE(!packsCarried.empty(), "[pvp-pack-pocket] a pack carried, not worn");
    CHECK_MESSAGE(fullCarried > 0, "[pvp-pack-full-pocket] with items in it");
    CHECK_MESSAGE(done > 20, "[pu-conservation] requests carried out: " << done << " of " << results.size());
    // (f) Both Clients have what the Match has, each item where the Match has it -- save what is inside a container whose
    // tree is not its player's (inventory-i4-move declaration 4.6) and what a corpse holds (inventory-i4-death
    // declaration 4.6), unless the tree lies on the ground or is a corpse's and the item was revealed to the player under
    // it (inventory-i4-search declaration 4.6). The searches stopped first (as one stops), so what is revealed holds
    // still while the Clients catch up.
    for (std::size_t i = 0; i < 2; ++i) {
        if (const K::EntityId player = PlayerOf(match, i + 1); player != 0) *match.GetMut<PW::Searching>(player) = PW::Searching{};
    }
    session.Frames(60);
    for (std::size_t i = 0; i < 2; ++i) {
        K::World& client = session.Client(i);
        CAPTURE(i);
        const K::EntityId own = PlayerOf(match, i + 1);
        std::size_t visible = 0;
        for (const K::EntityId id : match.Keys<PW::Item>()) {
            const PW::ItemIn* in = match.Get<PW::ItemIn>(id);
            if (in != nullptr) {
                K::EntityId root = in->holder;
                while (const PW::ItemIn* up = match.Get<PW::ItemIn>(root)) root = up->holder;
                const bool corpse = match.Get<PW::Corpse>(root) != nullptr;
                const bool revealed = (match.Get<PW::OnGround>(root) != nullptr || corpse) && match.Get<PW::Revealed>(own)->Has(root, id);
                if ((corpse || match.Get<PW::Item>(in->holder) != nullptr) && root != own && !revealed) {
                    CHECK_MESSAGE(client.Get<PW::Item>(id) == nullptr, "[pu-conservation] (f) " << (corpse ? "a corpse's items" : "another's container's contents")
                                                                       << " hidden: " << id);
                    continue;
                }
            }
            ++visible;
            REQUIRE_MESSAGE(client.Get<PW::Item>(id) != nullptr, "[pu-conservation] (f) " << id);
            const bool lying = match.Get<PW::OnGround>(id) != nullptr;
            CHECK(((client.Get<PW::OnGround>(id) != nullptr) == lying));
            if (!lying) CHECK(client.Get<PW::ItemIn>(id)->holder == match.Get<PW::ItemIn>(id)->holder);
        }
        CHECK(client.Keys<PW::Item>().size() == visible);
    }
}

// The training map's AK (weapon-switch declaration 0.6): picked up empty-handed it is changed to (the default weapon
// put away, the AK taken out: v8-arch-gyo2-unarmed-pickup-sync-seconds); it fires, and reloads from the rifle rounds
// picked up next to it.
TEST_CASE("world: pickups: the training map's AK, picked up empty-handed, is changed to, fires and reloads from the rifle rounds beside it") {
    PickupMatch match;
    const K::EntityId player = match.AddPlayer({6.9F, 0.0F, 7.0F}, 0.0F, {});
    const K::EntityId ak = PointItem(match.World(), kRiflePoint);
    REQUIRE_MESSAGE(ak != 0, "[ws-pickup-ak] the AK's point placed it");
    CHECK(match.World().Get<PW::Item>(ak)->definition == Definition("patchwood_ak"));
    CHECK(match.World().Get<PW::Magazine>(ak)->rounds == 30);
    match.PickAt(player, ak);
    REQUIRE_MESSAGE(match.InSlot(player, 1) == ak, "[ws-pickup-ak] into the first weapon slot");
    const std::uint64_t picked = match.World().Get<PW::PickupRecord>(player)->tick;
    CHECK_MESSAGE(*match.World().Get<PW::ActiveItem>(player) == (PW::ActiveItem{0, 1, picked, 0}), "[ws-pickup-ak] a change to it begins");
    match.Run(static_cast<int>(sim::TicksFor(1.0, static_cast<std::uint64_t>(kStep))));
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->slot == 1U, "[ws-pickup-ak] then held");
    const K::EntityId box = PointItem(match.World(), kRifleAmmoPoint);
    REQUIRE(box != 0);
    match.PickAt(player, box);
    const K::EntityId rounds = match.InSlot(player, 3);
    REQUIRE_MESSAGE(rounds != 0, "[ws-pickup-ak] the rifle rounds into the first pocket");
    CHECK(CountOf(match.World(), rounds) == 60);
    // A shot down at the floor ahead, then a reload: the rifle rounds, not nails.
    match.Step({{player, Math::Vec3{8.0F, 0.0F, 6.5F}}}, PW::kPressFire);
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(ak)->rounds == 29, "[ws-pickup-ak] it fires");
    match.Step({{player, Math::Vec3{8.0F, 0.0F, 6.5F}}}, PW::kPressReload);
    match.Run(static_cast<int>(sim::TicksFor(2.0, static_cast<std::uint64_t>(kStep))) + 4);
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(ak)->rounds == 30, "[ws-pickup-ak] reloaded");
    CHECK_MESSAGE(CountOf(match.World(), rounds) == 59, "[ws-pickup-ak] from the rifle rounds");
}

// item-funnel-refactor declaration 4.3, the user's Q1 A: MoveItems tells SwitchWeapons of the weapon picked up
// (WeaponTaken); the step after, SwitchWeapons begins the change as of the pickup's step.
TEST_CASE("world: pickups: a weapon picked up empty-handed: the hand is SwitchWeapons' the step after, as of the pickup's step") {
    PickupMatch match;
    const K::EntityId player = match.AddPlayer({6.9F, 0.0F, 7.0F}, 0.0F, {});
    const K::EntityId ak = PointItem(match.World(), kRiflePoint);
    REQUIRE(ak != 0);
    const auto [yaw, pitch] = Aim(match.World(), match.Body(player), TopOf(match.World(), ak));
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = yaw;
    look.pitch = pitch;
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    match.Steer(player, press);
    std::uint64_t tick = TickOf(match.World());
    while (TickOf(match.World()) == tick) match.Run(1);
    REQUIRE_MESSAGE(match.InSlot(player, 1) == ak, "picked up in that step");
    const std::uint64_t picked = match.World().Get<PW::PickupRecord>(player)->tick;
    CHECK(picked == TickOf(match.World()));
    CHECK_MESSAGE(*match.World().Get<PW::ActiveItem>(player) == PW::ActiveItem{}, "[ws-taken-next-step] the pickup's step leaves the hand alone");
    match.Steer(player, look);
    tick = TickOf(match.World());
    while (TickOf(match.World()) == tick) match.Run(1);
    CHECK_MESSAGE(*match.World().Get<PW::ActiveItem>(player) == (PW::ActiveItem{0, 1, picked, 0}),
                  "[ws-taken-next-step] the step after: a change to it, as of the pickup's step");
}

// The weapon picked up is moved out of its slot by a request of the same step (E first, then the requests): the step
// after, SwitchWeapons finds that slot no longer holds it and leaves the hand alone.
TEST_CASE("world: pickups: a weapon picked up and moved away in the same step is not taken out") {
    PickupMatch match;
    const K::EntityId player = match.AddPlayer({6.9F, 0.0F, 7.0F}, 0.0F, {{"pack_basic", "backpack", 0, 0}});
    const K::EntityId pack = match.InSlot(player, 7);
    REQUIRE(pack != 0);
    const K::EntityId ak = PointItem(match.World(), kRiflePoint);
    REQUIRE(ak != 0);
    const auto [yaw, pitch] = Aim(match.World(), match.Body(player), TopOf(match.World(), ak));
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = yaw;
    look.pitch = pitch;
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    match.Steer(player, press);
    match.World().ResourceMut<PW::ItemInbox>()->Put(
        PW::ItemAsked{match.World().Get<PW::Owner>(player)->userId, 0, 1, PW::ItemOp{PW::ItemOpKind::Move, ak, pack, 1, 0}});
    std::uint64_t tick = TickOf(match.World());
    while (TickOf(match.World()) == tick) match.Run(1);
    REQUIRE_MESSAGE(match.InSlot(pack, 1) == ak, "picked up into the first weapon slot, then moved into the pack");
    match.Steer(player, look);
    match.Run(4);
    CHECK_MESSAGE(*match.World().Get<PW::ActiveItem>(player) == PW::ActiveItem{}, "[ws-taken-moved] its slot no longer holds it: no change");
}

// The weapon slots taken, the AK picked up goes into a pocket: carried, the hand left alone (no change begun and undone).
TEST_CASE("world: pickups: a weapon picked up empty-handed into a pocket is not taken out") {
    PickupMatch match;
    const K::EntityId player = match.AddPlayer({6.9F, 0.0F, 7.0F}, 0.0F, {{"nailer_v2", "primary", 12, 0}, {"patchwood_ak", "secondary", 30, 0}});
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(0);
    const K::EntityId ak = PointItem(match.World(), kRiflePoint);
    REQUIRE(ak != 0);
    match.PickAt(player, ak);
    REQUIRE_MESSAGE(match.InSlot(player, 3) == ak, "[pvp-invui-wield-pickup] into the first pocket");
    for (int frame = 0; frame < 6; ++frame) {
        CHECK_MESSAGE(*match.World().Get<PW::ActiveItem>(player) == PW::ActiveItem::Holding(0), "[pvp-invui-wield-pickup] the hand as it was");
        match.Run(1);
    }
}

// The default weapon in hand while changing to the Nailer: the AK picked up goes to its slot, the change goes on.
TEST_CASE("world: pickups: a weapon picked up while changing from the default weapon leaves the change to finish") {
    PickupMatch match;
    const K::EntityId player = match.AddPlayer({6.9F, 0.0F, 7.0F}, 0.0F, {{"nailer_v2", "primary", 3, 0}});
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem{0, 1, TickOf(match.World()), 0};
    const K::EntityId ak = PointItem(match.World(), kRiflePoint);
    REQUIRE(ak != 0);
    match.PickAt(player, ak);
    REQUIRE_MESSAGE(match.InSlot(player, 2) == ak, "[ws-pickup-changing] into the secondary slot");
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->target == 1U, "[ws-pickup-changing] still changing to the Nailer");
    match.Run(120);
    const PW::ActiveItem& after = *match.World().Get<PW::ActiveItem>(player);
    CHECK_MESSAGE(after.slot == 1U, "[ws-pickup-changing] the Nailer in hand");
    CHECK_MESSAGE(!after.Changing(), "[ws-pickup-changing]");
}

// v8-arch-gyo2-unarmed-pickup-sync-seconds (1): a weapon picked up empty-handed is a change like any other -- the
// default weapon put away over its hide, the weapon taken out over its draw -- even while the default weapon is still
// being taken out (a holster just done): its draw is cut short as a select cuts it, not skipped.
TEST_CASE("world: pickups: a weapon picked up empty-handed is put in hand by a change: the default weapon's hide, then its draw") {
    PickupMatch match;
    const K::EntityId player = match.AddPlayer({6.9F, 0.0F, 7.0F}, 0.0F, {});
    // The default weapon still being taken out (as after a holster).
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem{0, 0, TickOf(match.World()), TickOf(match.World()) + 200};
    const K::EntityId ak = PointItem(match.World(), kRiflePoint);
    REQUIRE(ak != 0);
    const PW::Magazine full = *match.World().Get<PW::Magazine>(ak);
    match.PickAt(player, ak);
    REQUIRE(match.InSlot(player, 1) == ak);
    const std::uint64_t picked = match.World().Get<PW::PickupRecord>(player)->tick;
    const PW::ActiveItem begun = *match.World().Get<PW::ActiveItem>(player);
    CHECK_MESSAGE(begun.slot == 0U, "[ws-pickup-change] the default weapon in hand while it is put away");
    CHECK_MESSAGE(begun.target == 1U, "[ws-pickup-change] a change to the AK");
    CHECK_MESSAGE(begun.since == picked, "[ws-pickup-change] begun at the pickup's step");
    // The fists' hide (0.1 s), then the AK's draw (0.6 s), each from the content.
    const auto step = static_cast<std::uint64_t>(kStep);
    const std::uint64_t ready = picked + sim::TicksFor(0.1, step) + sim::TicksFor(0.6, step);
    match.Run(static_cast<int>(sim::TicksFor(0.1, step)) + 2);
    const PW::ActiveItem drawing = *match.World().Get<PW::ActiveItem>(player);
    CHECK_MESSAGE(drawing.slot == 1U, "[ws-pickup-change] the AK in hand after the fists' hide");
    CHECK_MESSAGE(drawing.readyTick == ready, "[ws-pickup-change] taken out over its draw, not ready at once");
    // Fire while it is taken out: nothing.
    const Math::Vec3 floor{8.0F, 0.0F, 6.5F};
    REQUIRE(TickOf(match.World()) + 8 < ready);
    match.Step({{player, floor}}, PW::kPressFire);
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(ak)->rounds == full.rounds, "[ws-pickup-change] no shot before its draw ends");
    while (TickOf(match.World()) <= ready) match.Run(1);
    match.Step({{player, floor}}, PW::kPressFire);
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(ak)->rounds == full.rounds - 1, "[ws-pickup-change] it fires once drawn");
}

// v8-arch-gyo2-unarmed-punch-review-fixes (the user's A): "empty-handed" is the default weapon in hand, however it came
// there. A player that put its Nailer away by choice and picks up a weapon changes to it as well (no state remembers
// the choice).
TEST_CASE("world: pickups: a player that put its weapon away by choice changes to a weapon it picks up") {
    PickupMatch match;
    const K::EntityId player = match.AddPlayer({6.9F, 0.0F, 7.0F}, 0.0F, {{"nailer_v2", "primary", 3, 0}});
    *match.World().GetMut<PW::ActiveItem>(player) = PW::ActiveItem::Holding(kPrimary);
    // The default weapon selected (the holster): the Nailer put away, the default weapon taken out.
    PW::PlayerInput holster;
    holster.present = 1;
    holster.select = PW::kSelectDefaultWeapon;
    match.Steer(player, holster);
    const std::uint64_t asked = TickOf(match.World());
    while (TickOf(match.World()) == asked) match.Run(1);
    match.Steer(player, PW::PlayerInput{.present = 1});
    match.Run(static_cast<int>(sim::TicksFor(2.0, static_cast<std::uint64_t>(kStep))));
    REQUIRE_MESSAGE(match.World().Get<PW::ActiveItem>(player)->slot == 0U, "the Nailer put away by choice");
    REQUIRE(!match.World().Get<PW::ActiveItem>(player)->Changing());
    const std::uint64_t ready = match.World().Get<PW::ActiveItem>(player)->readyTick;
    const K::EntityId ak = PointItem(match.World(), kRiflePoint);
    REQUIRE(ak != 0);
    match.PickAt(player, ak);
    REQUIRE(match.InSlot(player, 2) == ak);
    const std::uint64_t picked = match.World().Get<PW::PickupRecord>(player)->tick;
    CHECK_MESSAGE(*match.World().Get<PW::ActiveItem>(player) == (PW::ActiveItem{0, 2, picked, ready}),
                  "[ws-pickup-after-holster] a change to the AK begins at the pickup");
    match.Run(static_cast<int>(sim::TicksFor(1.0, static_cast<std::uint64_t>(kStep))));
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(player)->slot == 2U, "[ws-pickup-after-holster] the AK in hand");
}

TEST_CASE("world: pickups: a pickup that moves something writes the step's tick in the actor's PickupRecord; a refused one does not") {
    // The step whose E acts: the next fixed step after the press (Step holds the key for exactly one).
    const auto picked = [](PickupMatch& match, const K::EntityId player, const K::EntityId item) {
        const std::uint64_t before = TickOf(match.World());
        match.PickAt(player, item);
        return before;
    };
    SUBCASE("a gun, whole") {
        PickupMatch match;
        const K::EntityId gun = PointItem(match.World(), kGunPoint);
        const K::EntityId player = match.AddPlayer({6.5F, 0.0F, 4.5F}, 0.0F, {});
        match.Run(2);
        REQUIRE(match.World().Get<PW::PickupRecord>(player)->tick == 0U);
        const std::uint64_t before = picked(match, player, gun);
        REQUIRE(match.World().Get<PW::ItemIn>(gun) != nullptr);
        CHECK_MESSAGE(match.World().Get<PW::PickupRecord>(player)->tick == before + 1, "[pickup-record-whole]");
    }
    SUBCASE("a box, all of it into a stack held") {
        PickupMatch match;
        const K::EntityId box = PointItem(match.World(), kAmmoPointA);
        match.World().GetMut<PW::Stack>(box)->count = 10;
        const K::EntityId player = match.AddPlayer({7.0F, 0.0F, 4.0F}, 0.0F, {{"nail_ammo", "pocket_1", 0, 40}});
        match.Run(2);
        const std::uint64_t before = picked(match, player, box);
        REQUIRE(CountOf(match.World(), match.InSlot(player, kPocket1)) == 50);
        REQUIRE(match.World().Get<PW::Item>(box) == nullptr);
        CHECK_MESSAGE(match.World().Get<PW::PickupRecord>(player)->tick == before + 1, "[pickup-record-merge] merged whole");
    }
    SUBCASE("a box, part of it into a stack held") {
        PickupMatch match;
        const K::EntityId box = PointItem(match.World(), kAmmoPointA);
        const K::EntityId player = match.AddPlayer({7.0F, 0.0F, 4.0F}, 0.0F, {{"nail_ammo", "pocket_1", 0, 40},
                                                                       {"nail_ammo", "pocket_2", 0, 60},
                                                                       {"nail_ammo", "pocket_3", 0, 60},
                                                                       {"nail_ammo", "pocket_4", 0, 60},
                                                                       {"nail_ammo", "pocket_5", 0, 60},
                                                                       {"nail_ammo", "pocket_6", 0, 60}});
        match.Run(2);
        const std::uint64_t before = picked(match, player, box);
        REQUIRE(CountOf(match.World(), box) == 40);
        REQUIRE(match.World().Get<PW::OnGround>(box) != nullptr);
        CHECK_MESSAGE(match.World().Get<PW::PickupRecord>(player)->tick == before + 1, "[pickup-record-merge] part, the rest left");
    }
    SUBCASE("refused: no room") {
        PickupMatch match;
        const K::EntityId box = PointItem(match.World(), kAmmoPointA);
        const K::EntityId player = match.AddPlayer({7.0F, 0.0F, 4.0F}, 0.0F, {{"nail_ammo", "pocket_1", 0, 60},
                                                                       {"nail_ammo", "pocket_2", 0, 60},
                                                                       {"nail_ammo", "pocket_3", 0, 60},
                                                                       {"nail_ammo", "pocket_4", 0, 60},
                                                                       {"nail_ammo", "pocket_5", 0, 60},
                                                                       {"nail_ammo", "pocket_6", 0, 60}});
        match.Run(2);
        picked(match, player, box);
        REQUIRE(CountOf(match.World(), box) == 60);
        CHECK_MESSAGE(match.World().Get<PW::PickupRecord>(player)->tick == 0U, "[pickup-record-refused]");
    }
}
