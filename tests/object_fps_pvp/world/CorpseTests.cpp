// A dead or departing player's items left on a corpse (world/Corpses.hpp; inventory-i4-death declaration 4.2 to 4.6):
// where the death rules say corpse, the step a player dies leaves one corpse under it holding what it held itself, each
// item in its slot, what is inside a container staying there; nothing held, no corpse. The corpse is seen by every
// connection, what is on it by none. LeaveCorpses runs in ItemMoveSet, after JudgeShots and before MoveItems.
#include <doctest/doctest.h>

#include "CarriedTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/MonsterLoot.hpp"
#include "object_fps_pvp/world/RoundReport.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "engine/physics_3d/Collider.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <set>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

using List = std::vector<PW::CarriedItem>;

// A Match whose players a test puts in itself (no connection), on the stage given (an index into the content's stages;
// the first, the training ground, leaves a dead player's items on a corpse).
struct CorpseMatch : PlayedMatch {
    explicit CorpseMatch(const std::size_t stage = 0) : PlayedMatch(ShippedContent(), 0, 0, {}, stage) {}
    // The player falls out of the arena in the next step (its feet below the kill height: MovePlayers kills it).
    void FallOut(const K::EntityId id) { World().GetMut<PW::PlayerBody>(id)->feet.y = World().Resource<PW::GameRules>()->arena.killHeight - 1.0F; }
};

PW::PlayerInput Input(const float yaw, const float pitch = 0.0F) {
    PW::PlayerInput input;
    input.present = 1;
    input.yaw = yaw;
    input.pitch = pitch;
    return input;
}
PW::PlayerInput Pressing(const PW::PressKey key, const float yaw, const float pitch = 0.0F) {
    PW::PlayerInput input = Input(yaw, pitch);
    input.Press(key, true);
    return input;
}
// From the eye (1.6) at the chest (1.2) of a player `distance` ahead.
float ChestPitch(const float distance) { return -std::atan2(1.2F - 1.6F, distance); }

// What a holder holds itself: each item with its slot.
std::map<K::EntityId, std::uint32_t> HeldBy(K::World& world, const K::EntityId holder) {
    std::map<K::EntityId, std::uint32_t> held;
    if (const PW::HeldItems* list = world.Get<PW::HeldItems>(holder)) {
        for (const K::EntityId item : *list) held[item] = world.Get<PW::ItemIn>(item)->slot;
    }
    return held;
}

// A Nailer, nails in a pocket and a pack with nails inside.
const List& WithPack() {
    static const List list = {Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 60),
                              Entry("pack_basic", "backpack", 0, 0, {Entry("nail_ammo", "pack_2", 0, 30)})};
    return list;
}

K::EntityId PackOf(K::World& world, const std::map<K::EntityId, std::uint32_t>& held) {
    for (const auto& [item, slot] : held) {
        if (world.Get<PW::HeldItems>(item) != nullptr) return item;
    }
    return 0;
}

} // namespace

TEST_CASE("world: corpses: on the training ground a shot player leaves one corpse under it with what it held, each in its slot") {
    CorpseMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>, WithPack());
    const std::map<K::EntityId, std::uint32_t> before = HeldBy(match.World(), b);
    REQUIRE(before.size() == 3);
    const K::EntityId pack = PackOf(match.World(), before);
    REQUIRE(pack != 0);
    const std::map<K::EntityId, std::uint32_t> inPack = HeldBy(match.World(), pack);
    REQUIRE(inPack.size() == 1);
    match.World().GetMut<PW::PlayerCombat>(b)->hp = 1'000;
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
    match.Run(1);
    REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
    const std::vector<K::EntityId> corpses = match.World().Keys<PW::Corpse>();
    REQUIRE_MESSAGE(corpses.size() == 1, "[pvp-i4death-corpse] one corpse in the step it died");
    const K::EntityId corpse = corpses.front();
    const PW::Corpse& left = *match.World().Get<PW::Corpse>(corpse);
    const PW::PlayerBody& body = *match.World().Get<PW::PlayerBody>(b);
    CHECK_MESSAGE(left.character == 0U, "[pvp-i4death-corpse-value] the players' character");
    CHECK_MESSAGE(left.user == match.World().Get<PW::Owner>(b)->userId, "[pvp-i4death-corpse-value] its user");
    CHECK_MESSAGE(left.tick == match.Combat(b).lifeTick, "[pvp-i4death-corpse-value] the step it died: the death clip's start");
    CHECK_MESSAGE(left.yaw == body.yaw, "[pvp-i4death-corpse-value] facing as it did");
    CHECK_MESSAGE(left.of == b, "[pvp-i4death-corpse-value] who died");
    CHECK_MESSAGE(match.World().Get<PW::MonsterRemains>(corpse) == nullptr, "[ml-player-corpse] it never goes");
    CHECK_MESSAGE((left.at.x == body.feet.x && left.at.z == body.feet.z), "[pvp-i4death-corpse-value] under its feet");
    CHECK_MESSAGE(left.at.y == doctest::Approx(0.0F).epsilon(1e-4), "[pvp-i4death-corpse-value] on the floor");
    // What it held itself is the corpse's now, each in its own slot; what the pack holds stays in the pack.
    CHECK_MESSAGE(HeldBy(match.World(), corpse) == before, "[pvp-i4death-corpse-slots] each in the slot it had");
    CHECK_MESSAGE(HeldBy(match.World(), b).empty(), "[pvp-i4death-corpse] nothing left on the dead");
    CHECK_MESSAGE(HeldBy(match.World(), pack) == inPack, "[pvp-i4death-corpse-tree] the pack's contents stay in it");
    // A corpse holds no more: the dead lying there for steps leaves no second one.
    match.Steer(a, Input(0.0F));
    match.Run(30);
    REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
    CHECK_MESSAGE(match.World().Keys<PW::Corpse>().size() == 1U, "[pvp-i4death-corpse-once] one corpse for one death");
}

TEST_CASE("world: corpses: what a player has in its quick slot goes the way of its pockets: onto the corpse, or kept where the dead keep theirs") {
    const List carried{Entry("nail_ammo", "pocket_1", 0, 60), Entry("bandage", "quick", 0, 2)};
    for (const auto* stage : {"training", "field"}) {
        CAPTURE(stage);
        CorpseMatch match(*ShippedContent()->FindStage(stage));
        const K::EntityId player = match.AddPlayer({5, 0, 3}, 0.0F, carried);
        const std::map<K::EntityId, std::uint32_t> before = HeldBy(match.World(), player);
        REQUIRE(before.size() == 2U);
        match.FallOut(player);
        match.Run(1);
        REQUIRE(match.Combat(player).life == sim::LifeState::Dead);
        const std::vector<K::EntityId> corpses = match.World().Keys<PW::Corpse>();
        REQUIRE(corpses.size() == (std::string(stage) == "training" ? 1U : 0U));
        CHECK_MESSAGE(HeldBy(match.World(), corpses.empty() ? player : corpses.front()) == before, "[pvp-quick-death]");
    }
}

// inventory-i4-corpse-search declaration 7.1: the corpse a death leaves (not one a test lays) is what a search finds.
TEST_CASE("world: corpses: the corpse a shot player leaves is searched: E at it, its first slot's item revealed first") {
    CorpseMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>, WithPack());
    const std::map<K::EntityId, std::uint32_t> before = HeldBy(match.World(), b);
    const auto first = std::min_element(before.begin(), before.end(), [](const auto& x, const auto& y) { return x.second < y.second; });
    REQUIRE(first != before.end());
    match.World().GetMut<PW::PlayerCombat>(b)->hp = 1'000;
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
    match.Run(1);
    REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
    REQUIRE(match.World().Keys<PW::Corpse>().size() == 1U);
    const K::EntityId corpse = match.World().Keys<PW::Corpse>().front();
    match.Steer(a, Input(0.0F));
    match.Run(3);
    // Beside the corpse (b fell backwards, away from a), looking at the centre of its box.
    match.World().GetMut<PW::PlayerBody>(a)->feet = {5.6F, 0.0F, 8.5F};
    const GYO::Engine::Transform::Transform* pose = match.World().Get<GYO::Engine::Transform::Transform>(corpse);
    REQUIRE_MESSAGE(pose != nullptr, "the corpse has its box");
    const PW::PlayerInput look = LookFrom(Math::Vec3{5.6F, sim::EyeHeight(match.World().Resource<PW::GameRules>()->characters.Player().bodySize, false), 8.5F}, pose->translation);
    match.Steer(a, Pressing(PW::kPressInteract, look.yaw, look.pitch));
    match.Run(1);
    match.Steer(a, Input(look.yaw, look.pitch));
    match.Run(1);
    REQUIRE_MESSAGE(match.World().Get<PW::Searching>(a)->holder == corpse, "a searches the corpse b left");
    for (int i = 0; i < 200 && match.World().Get<PW::Revealed>(a)->items.empty(); ++i) match.Run(1);
    const PW::Revealed& revealed = *match.World().Get<PW::Revealed>(a);
    CHECK_MESSAGE((revealed.items.size() == 1U && revealed.Has(corpse, first->first)), "the item of b's first slot, first");
}

// inventory-i4-corpse-search declaration 7.1: a corpse's box does not stop a shot (a Sensor: the shots' walls leave it
// out). The corpse lies on a ledge across the shot's line (its box checked to hold the line), and the player behind dies.
TEST_CASE("world: corpses: a shot passes through a corpse's box: the player behind it is hit") {
    CorpseMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>);
    const K::EntityId corpse = 7'400'001;
    match.World().Insert(corpse, PW::Corpse{.character = 0, .user = 9'000, .at = {5.0F, 1.25F, 5.5F}, .yaw = std::numbers::pi_v<float> / 2.0F, .tick = 0});
    match.Run(1);
    const GYO::Engine::Transform::Transform* pose = match.World().Get<GYO::Engine::Transform::Transform>(corpse);
    const GYO::Engine::Physics3d::Collider* box = match.World().Get<GYO::Engine::Physics3d::Collider>(corpse);
    REQUIRE((pose != nullptr && box != nullptr));
    const auto* cuboid = std::get_if<GYO::Engine::Physics3d::Cuboid>(&box->shape);
    REQUIRE(cuboid != nullptr);
    // Lying across (a quarter turn): its long side along x. The shot's line (eye 1.6 m at z 3 to the chest, 1.2 m at z 8)
    // at the box's middle is inside it.
    const Math::Vec3 middle = pose->translation;
    const float lineY = 1.6F - 0.4F * (middle.z - 3.0F) / 5.0F;
    REQUIRE_MESSAGE(std::abs(lineY - middle.y) < cuboid->halfExtents.y, "the shot's line goes through the box: " << lineY << " vs " << middle.y);
    REQUIRE(std::abs(5.0F - middle.x) < cuboid->halfExtents.z);
    match.World().GetMut<PW::PlayerCombat>(b)->hp = 1'000;
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
    match.Run(1);
    CHECK_MESSAGE(match.Combat(b).life == sim::LifeState::Dead, "[pvp-i4cs-not-sensor] the shot through the corpse hits the player behind");
}

// Two deaths in one step: one shot, one fallen (two players do not shoot each other dead in one step: JudgeShots takes
// the shots by ascending id and passes a shooter already dead).
TEST_CASE("world: corpses: two players who die in one step leave a corpse each, by ascending id") {
    CorpseMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>, WithPack());
    const K::EntityId c = match.AddPlayer({9, 0, 8}, 0.0F);
    const std::map<K::EntityId, std::uint32_t> heldB = HeldBy(match.World(), b);
    const std::map<K::EntityId, std::uint32_t> heldC = HeldBy(match.World(), c);
    // a fires its loadout's weapon: b is shot, c falls.
    match.World().GetMut<PW::PlayerCombat>(b)->hp = 1;
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
    match.FallOut(c);
    match.Run(1);
    REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
    REQUIRE(match.Combat(c).life == sim::LifeState::Dead);
    REQUIRE(match.Combat(b).lifeTick == match.Combat(c).lifeTick);
    std::vector<K::EntityId> corpses = match.World().Keys<PW::Corpse>();
    std::sort(corpses.begin(), corpses.end());
    REQUIRE_MESSAGE(corpses.size() == 2, "[pvp-i4death-both] a corpse each");
    CHECK_MESSAGE(match.World().Get<PW::Corpse>(corpses[0])->user == match.World().Get<PW::Owner>(b)->userId, "[pvp-i4death-both] by ascending id");
    CHECK_MESSAGE(match.World().Get<PW::Corpse>(corpses[1])->user == match.World().Get<PW::Owner>(c)->userId, "[pvp-i4death-both] by ascending id");
    CHECK_MESSAGE(HeldBy(match.World(), corpses[0]) == heldB, "[pvp-i4death-both] each with its own items");
    CHECK_MESSAGE(HeldBy(match.World(), corpses[1]) == heldC, "[pvp-i4death-both] each with its own items");
}

// What the authority counts of each player's round (pvp-result-page declaration 2.1).
TEST_CASE("world: corpses: a death counts once, for who struck the dead in that step; one that falls counts for nobody, who struck it before neither") {
    CorpseMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>, WithPack());
    const auto kills = [&](const K::EntityId id) { return match.World().Get<PW::RoundTally>(id)->playersKilled; };
    const auto shoot = [&] {
        match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
        match.Run(1);
        match.Steer(a, Input(0.0F, ChestPitch(5.0F)));
    };
    SUBCASE("shot dead") {
        const List had = PW::CarriedOf(match.World(), b);
        REQUIRE(had == WithPack());
        match.World().GetMut<PW::PlayerCombat>(b)->hp = 1;
        shoot();
        REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
        REQUIRE(match.World().Keys<PW::Corpse>().size() == 1);
        CHECK_MESSAGE(kills(a) == 1U, "[pvp-result-kill] " << kills(a));
        CHECK_MESSAGE(match.World().Get<PW::RoundTally>(b)->carriedAtDeath == had, "[pvp-result-at-death] though a corpse has it all now");
        match.Run(20);
        CHECK_MESSAGE(kills(a) == 1U, "[pvp-result-kill-once] still dead: " << kills(a));
        CHECK_MESSAGE(kills(b) == 0U, "[pvp-result-kill] the dead killed nobody");
    }
    SUBCASE("struck, then fallen") {
        shoot();
        REQUIRE(match.Combat(b).life == sim::LifeState::Alive);
        REQUIRE(match.World().Get<PW::HitLog>(b)->Last() != nullptr);
        match.FallOut(b);
        match.Run(1);
        REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
        CHECK_MESSAGE(kills(a) == 0U, "[pvp-result-kill-fallen] " << kills(a));
    }
}

TEST_CASE("world: corpses: a player shot mid-reload: the weapon on its corpse loses the reload and is never loaded") {
    CorpseMatch match;
    const K::EntityId a = match.AddPlayer({5, 0, 3}, 0.0F);
    const K::EntityId b = match.AddPlayer({5, 0, 8}, std::numbers::pi_v<float>, {Entry("nailer_v2", "primary", 5, 0), Entry("nail_ammo", "pocket_1", 0, 60)});
    const K::EntityId nailer = PW::ItemInSlot(match.World(), b, 1);
    const K::EntityId nails = PW::ItemInSlot(match.World(), b, 3);
    REQUIRE(nailer != 0);
    REQUIRE(nails != 0);
    match.Steer(b, Pressing(PW::kPressReload, std::numbers::pi_v<float>));
    match.Run(1);
    match.Steer(b, Input(std::numbers::pi_v<float>));
    const std::uint64_t reloadEnd = match.World().Get<PW::WeaponTiming>(nailer)->reloadEndTick;
    REQUIRE(reloadEnd != 0U);
    match.World().GetMut<PW::PlayerCombat>(b)->hp = 1;
    match.Steer(a, Pressing(PW::kPressFire, 0.0F, ChestPitch(5.0F)));
    match.Run(1);
    match.Steer(a, Input(0.0F));
    REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
    REQUIRE(match.World().Keys<PW::Corpse>().size() == 1);
    const K::EntityId corpse = match.World().Keys<PW::Corpse>().front();
    REQUIRE(match.World().Get<PW::ItemIn>(nailer)->holder == corpse);
    CHECK_MESSAGE(match.World().Get<PW::WeaponTiming>(nailer)->reloadEndTick == 0U, "[pvp-i4death-reload] the reload is dropped");
    // Past the reload's end: nothing loaded, the nails where they were.
    while (TickOf(match.World()) <= reloadEnd + 2) match.Run(1);
    CHECK_MESSAGE(match.World().Get<PW::Magazine>(nailer)->rounds == 5U, "[pvp-i4death-reload] nothing loaded");
    CHECK(match.World().Get<PW::Stack>(nails)->count == 60U);
    CHECK(match.World().Get<PW::ItemIn>(nails)->holder == corpse);
}

TEST_CASE("world: corpses: on the field a dead player keeps its items and leaves no corpse") {
    CorpseMatch match(Field());
    const K::EntityId b = match.AddPlayer({5, 0, 8}, 0.0F, WithPack());
    const std::map<K::EntityId, std::uint32_t> before = HeldBy(match.World(), b);
    match.FallOut(b);
    match.Run(1);
    REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
    CHECK_MESSAGE(match.World().Keys<PW::Corpse>().empty(), "[pvp-i4death-keep] no corpse where the rules keep the items");
    CHECK_MESSAGE(HeldBy(match.World(), b) == before, "[pvp-i4death-keep] its items on it");
}

TEST_CASE("world: corpses: a fall leaves a corpse as a shot does; the respawn comes back empty-handed; one with nothing leaves none") {
    CorpseMatch match;
    // One pack worn, another in a pocket, nails in each.
    List two = WithPack();
    two.push_back(Entry("pack_basic", "pocket_2", 0, 0, {Entry("nail_ammo", "pack_4", 0, 7)}));
    const K::EntityId b = match.AddPlayer({5, 0, 8}, 0.0F, two);
    const K::EntityId bare = match.AddPlayer({8, 0, 8}, 0.0F, {});
    const std::map<K::EntityId, std::uint32_t> before = HeldBy(match.World(), b);
    const K::EntityId spare = PW::ItemInSlot(match.World(), b, 4);
    const std::map<K::EntityId, std::uint32_t> inSpare = HeldBy(match.World(), spare);
    REQUIRE(inSpare.size() == 1);
    // Both die in one step: each its own, by ascending id (the empty-handed one leaves none).
    match.FallOut(b);
    match.FallOut(bare);
    match.Run(1);
    REQUIRE(match.Combat(b).life == sim::LifeState::Dead);
    REQUIRE(match.Combat(bare).life == sim::LifeState::Dead);
    const std::vector<K::EntityId> corpses = match.World().Keys<PW::Corpse>();
    REQUIRE_MESSAGE(corpses.size() == 1, "[pvp-i4death-empty] a player holding nothing leaves no corpse");
    CHECK(match.World().Get<PW::Corpse>(corpses.front())->user == match.World().Get<PW::Owner>(b)->userId);
    CHECK(HeldBy(match.World(), corpses.front()) == before);
    CHECK_MESSAGE(HeldBy(match.World(), spare) == inSpare, "[pvp-pack-full-carried] died with: what is in the pocket's pack stays in it");
    // Back after the death rules' time with nothing: its default weapon in hand.
    for (int i = 0; i < 400 && match.Combat(b).life != sim::LifeState::Alive; ++i) match.Run(1);
    REQUIRE(match.Combat(b).life == sim::LifeState::Alive);
    CHECK_MESSAGE(HeldBy(match.World(), b).empty(), "[pvp-i4death-respawn-empty] it comes back with nothing");
    CHECK_MESSAGE(match.World().Get<PW::ActiveItem>(b)->slot == 0U, "[pvp-i4death-respawn-empty] its default weapon in hand");
    CHECK(match.World().Keys<PW::Corpse>().size() == 1U);
}

TEST_CASE("world: corpses: a Local World follows its stage's death rules: the training ground leaves a corpse") {
    O::ProductDescription description;
    description.name = "pvp-solo";
    ReadShippedMaps(description);
    description.worlds.push_back(Stepped(PW::LocalWorld({.content = ShippedContent(), .arena = 0, .localUser = 9, .spawn = 0, .carried = {{9, WithPack()}}})));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    K::World& world = GameWorld(*product);
    REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    const std::map<K::EntityId, std::uint32_t> before = HeldBy(world, player);
    REQUIRE(before.size() == 3);
    world.GetMut<PW::PlayerBody>(player)->feet.y = world.Resource<PW::GameRules>()->arena.killHeight - 1.0F;
    REQUIRE(static_cast<bool>(product->RunFrame()));
    REQUIRE(world.Get<PW::PlayerCombat>(player)->life == sim::LifeState::Dead);
    const std::vector<K::EntityId> corpses = world.Keys<PW::Corpse>();
    REQUIRE_MESSAGE(corpses.size() == 1, "[pvp-i4death-local] the Local World leaves the corpse its stage says");
    CHECK(HeldBy(world, corpses.front()) == before);
}

TEST_CASE("world: corpses: every Client sees the corpse; none sees what is on it, the dead's own neither") {
    Session session(2, 4);
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId dead = PlayerOf(match, 1);
    REQUIRE(dead != 0);
    std::set<K::EntityId> tree;
    for (std::vector<K::EntityId> level{dead}; !level.empty();) {
        std::vector<K::EntityId> inner;
        for (const K::EntityId at : level) {
            for (const auto& [item, slot] : HeldBy(match, at)) inner.push_back(item);
        }
        tree.insert(inner.begin(), inner.end());
        level = std::move(inner);
    }
    REQUIRE_FALSE(tree.empty());
    for (std::size_t i = 0; i < 2; ++i) {
        for (const K::EntityId item : tree) REQUIRE(session.Client(i).Get<PW::Item>(item) != nullptr);
    }
    match.GetMut<PW::PlayerBody>(dead)->feet.y = match.Resource<PW::GameRules>()->arena.killHeight - 1.0F;
    session.Frames(30);
    const std::vector<K::EntityId> corpses = match.Keys<PW::Corpse>();
    REQUIRE(corpses.size() == 1);
    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(i);
        K::World& client = session.Client(i);
        CHECK_MESSAGE(client.Get<PW::Corpse>(corpses.front()) != nullptr, "[pvp-i4death-corpse-seen] the corpse itself is seen");
        for (const K::EntityId item : tree) CHECK_MESSAGE(client.Get<PW::Item>(item) == nullptr, "[pvp-i4death-corpse-hidden] " << item);
    }
}

TEST_CASE("world: corpses: LeaveCorpses and MoveItems are ItemMoveSet's: after JudgeShots, LeaveCorpses before MoveItems") {
    CorpseMatch match;
    const auto edges = match.World().Types().OrderGraph(O::DefaultSchedules::fixed);
    const auto declared = [&](const std::string& first, const std::string& second) {
        return std::find_if(edges.begin(), edges.end(), [&](const K::OrderEdge& edge) {
                   return edge.first == first && edge.second == second && edge.source == K::OrderSource::Declared;
               }) != edges.end();
    };
    CHECK_MESSAGE(declared("JudgeShots", "LeaveCorpses"), "[pvp-i4death-set-order] the set's after reaches LeaveCorpses");
    CHECK_MESSAGE(declared("JudgeShots", "MoveItems"), "[pvp-i4death-set-order] and MoveItems");
    CHECK_MESSAGE(declared("LeaveCorpses", "MoveItems"), "[pvp-i4death-set-order] LeaveCorpses before MoveItems");
    CHECK(match.World().Types().UnresolvedOrders().empty());
}
