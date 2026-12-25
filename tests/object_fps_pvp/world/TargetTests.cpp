// The targets set (world/Targets.hpp; overhead-ui declaration 3.5) and what the core says of a shot that meets one
// (JudgeShots, O8 (a')), from outside, with the shipped content and its survival team rule: pvp_arena's scene has three
// targets: 101 at (2.5, 0, 16) and 102 at (8, 0, 16) (0.6 x 1.8 x 0.3 m, 150 points, whole again 3 s
// after they break) and 103 at (15, 0, 16) (1.2 x 2.4 x 0.4 m, 600 points, 5 s). A shooter at (2.5, 0, 13) looking
// along +Z meets 101's near face (z 15.85) 2.85 m away.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include <algorithm>

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/Targets.hpp"

#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/transform/Transform.hpp"

#include <numbers>
#include <string>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

constexpr K::EntityId kTarget = PW::SceneEntity(101);
constexpr K::EntityId kBig = PW::SceneEntity(103);
constexpr Math::Vec3 kBefore{2.5F, 0.0F, 13.0F};
// From kBefore to 101's near face.
constexpr float kToNearFace = 2.85F;

struct TargetMatch : PlayedMatch {
    explicit TargetMatch(const std::size_t arena = 0) : PlayedMatch(ShippedContent(), Survival(), arena) {}
    const PW::TargetState& State(const K::EntityId target = kTarget) {
        const PW::TargetState* state = World().Get<PW::TargetState>(target);
        REQUIRE(state != nullptr);
        return *state;
    }
    const PW::ShotRecord& Shot(const K::EntityId shooter) { return *World().Get<PW::ShotRecord>(shooter); }
    // A shot's damage on a target (it has no parts): the shipped weapon's.
    std::uint32_t BodyHit(const std::uint32_t hp) { return sim::ShotDamage(World().Resource<PW::GameRules>()->weapons.front().rules, hp); }
    // The shooter fires at the target until it breaks (at most a dozen shots): the shots it took.
    int Break(const K::EntityId shooter, const K::EntityId target = kTarget) {
        int shots = 0;
        while (State(target).brokenTick == 0 && shots < 12) {
            Tap(shooter, PW::kPressFire);
            ++shots;
        }
        return shots;
    }
};

} // namespace

TEST_CASE("world: targets: the shipped survival puts pvp_arena's targets, whole, standing on their bottoms") {
    TargetMatch match;
    for (const std::uint32_t id : {101U, 102U, 103U}) {
        CAPTURE(id);
        const K::EntityId entity = PW::SceneEntity(id);
        const PW::TargetShape* shape = match.World().Get<PW::TargetShape>(entity);
        REQUIRE_MESSAGE(shape != nullptr, "[pvp-target-put] the scene's target is at its id's entity");
        CHECK_MESSAGE(match.State(entity) == (PW::TargetState{shape->health, 0}), "[pvp-target-put] whole");
        CHECK_MESSAGE(match.World().Get<PW::Shootable>(entity) != nullptr, "[pvp-target-put] a shot answers for it");
        CHECK(match.World().Get<P::Collider>(entity) != nullptr);
        CHECK(match.World().Get<GYO::Engine::Net::Placed>(entity) != nullptr);
    }
    const PW::TargetShape& small = *match.World().Get<PW::TargetShape>(kTarget);
    CHECK(small.health == 150'000);
    CHECK(small.bar == PW::TargetBar::Engaged);
    CHECK(small.name.empty());
    const T::Transform* pose = match.World().Get<T::Transform>(kTarget);
    REQUIRE(pose != nullptr);
    CHECK_MESSAGE(pose->translation.y == doctest::Approx(0.9F), "[pvp-target-pose] its centre half its height up");
    CHECK(pose->translation.z == doctest::Approx(16.0F));
    const PW::TargetShape& big = *match.World().Get<PW::TargetShape>(kBig);
    CHECK(big.bar == PW::TargetBar::Always);
    CHECK(big.name == "大きな的");
}

TEST_CASE("world: targets: a shot that meets a target names it, deals the core's damage to no one, and the target takes a body hit") {
    TargetMatch match;
    const K::EntityId shooter = match.AddPlayer(kBefore);
    match.Run(2);
    const std::uint32_t whole = match.State().hp;
    match.Tap(shooter, PW::kPressFire);
    const PW::ShotRecord& shot = match.Shot(shooter);
    CHECK_MESSAGE(shot.kind == sim::ShotHitKind::World, "[pvp-target-judged] the core says: the world, no damage of its own");
    CHECK_MESSAGE(shot.target == kTarget, "[pvp-target-judged] and names the Shootable it met");
    CHECK(shot.damage == 0);
    CHECK(shot.part == sim::HitPart::None);
    CHECK(shot.distance == doctest::Approx(kToNearFace).epsilon(1e-3));
    CHECK_MESSAGE(match.State().hp == whole - match.BodyHit(whole), "[pvp-target-damage] a body hit's damage");
    CHECK(match.State().brokenTick == 0);
}

TEST_CASE("world: targets: a shot that meets what is not Shootable names nothing") {
    SUBCASE("a door") {
        TargetMatch match;
        const K::EntityId shooter = match.AddPlayer({14.5F, 0.0F, 3.5F});
        match.Tap(shooter, PW::kPressFire);
        CHECK(match.Shot(shooter).kind == sim::ShotHitKind::World);
        CHECK_MESSAGE(match.Shot(shooter).target == 0, "[pvp-target-only-shootable] a door is not Shootable");
        CHECK(match.Shot(shooter).distance == doctest::Approx(0.45F).epsilon(1e-3));
    }
    SUBCASE("the map's wall") {
        TargetMatch match;
        const K::EntityId shooter = match.AddPlayer(kBefore, std::numbers::pi_v<float>);
        match.Tap(shooter, PW::kPressFire, std::numbers::pi_v<float>);
        CHECK(match.Shot(shooter).kind == sim::ShotHitKind::World);
        CHECK_MESSAGE(match.Shot(shooter).target == 0, "[pvp-target-only-shootable] a map wall is not Shootable");
    }
    SUBCASE("the floor") {
        TargetMatch match;
        const K::EntityId shooter = match.AddPlayer(kBefore);
        PW::PlayerInput down;
        down.present = 1;
        down.pitch = 1.2F;
        down.Press(PW::kPressFire, true);
        match.Steer(shooter, down);
        match.Run(4);
        CHECK(match.Shot(shooter).kind == sim::ShotHitKind::World);
        CHECK_MESSAGE(match.Shot(shooter).target == 0, "[pvp-target-only-shootable] the floor names nothing");
        CHECK(match.State().hp == match.World().Get<PW::TargetShape>(kTarget)->health);
    }
}

TEST_CASE("world: targets: a player in front of a target is hit; a target in front of a player stops the shot") {
    SUBCASE("player in front") {
        TargetMatch match;
        const K::EntityId shooter = match.AddPlayer(kBefore);
        const K::EntityId rival = match.AddPlayer({2.5F, 0.0F, 14.5F}, std::numbers::pi_v<float>);
        match.Run(2);
        match.Tap(shooter, PW::kPressFire);
        CHECK(match.Shot(shooter).kind == sim::ShotHitKind::Player);
        CHECK(match.Shot(shooter).target == rival);
        CHECK(match.World().Get<PW::PlayerCombat>(rival)->hp < ShippedContent()->characters.Player().stats.maximumHp);
        CHECK_MESSAGE(match.State().hp == match.World().Get<PW::TargetShape>(kTarget)->health, "[pvp-target-damage] the target behind is not hit");
    }
    SUBCASE("target in front") {
        TargetMatch match;
        const K::EntityId shooter = match.AddPlayer(kBefore);
        const K::EntityId rival = match.AddPlayer({2.5F, 0.0F, 17.0F}, std::numbers::pi_v<float>);
        match.Run(2);
        match.Tap(shooter, PW::kPressFire);
        CHECK(match.Shot(shooter).target == kTarget);
        CHECK_MESSAGE(match.World().Get<PW::PlayerCombat>(rival)->hp == ShippedContent()->characters.Player().stats.maximumHp, "the target stops the shot");
    }
}

TEST_CASE("world: targets: at nothing left a target breaks, takes no more, and is whole again after its reset time") {
    TargetMatch match;
    const K::EntityId shooter = match.AddPlayer(kBefore);
    match.Run(2);
    const std::uint32_t whole = match.State().hp;
    const int shots = match.Break(shooter);
    REQUIRE_MESSAGE(match.State().hp == 0, "[pvp-target-reset] broken, it stays at nothing until its reset time");
    CHECK(shots == static_cast<int>((whole + match.BodyHit(whole) - 1) / match.BodyHit(whole)));
    const std::uint64_t broke = match.State().brokenTick;
    CHECK_MESSAGE(broke != 0, "[pvp-target-break] at 0 it breaks");
    // Broken: a shot is stopped by it but names nothing (it is not Shootable while broken), it takes nothing and stays
    // broken from the same tick.
    match.Tap(shooter, PW::kPressFire);
    CHECK(match.Shot(shooter).target == 0);
    CHECK_MESSAGE(match.State().hp == 0, "[pvp-target-broken-takes-none]");
    CHECK(match.State().brokenTick == broke);
    // Whole again 3 s (in the World's steps) after it broke, not before.
    const std::uint64_t now = match.World().Resource<GYO::Engine::WorldTime::Tick>()->value;
    const auto step = static_cast<std::uint64_t>(match.World().Resource<GYO::Engine::WorldTime::FixedTime>()->accumulator.Step());
    const std::uint64_t reset = broke + sim::TicksFor(3.0, step);
    REQUIRE(now < reset);
    while (match.World().Resource<GYO::Engine::WorldTime::Tick>()->value + 1 < reset) {
        match.Run(1);
        if (match.World().Resource<GYO::Engine::WorldTime::Tick>()->value + 1 < reset) {
            CHECK_MESSAGE(match.State().hp == 0, "[pvp-target-reset] not before its reset time");
        }
    }
    match.Run(4);
    CHECK_MESSAGE(match.State() == (PW::TargetState{whole, 0}), "[pvp-target-reset] whole again");
}

// The playtest of 2026-12-06: a shot at a broken target showed the hit marker (the Client marks what a shot names).
// While broken, a target is not Shootable: a shot is still stopped by it, but names nothing; whole again, it is.
TEST_CASE("world: targets: a broken target stops a shot but is not named until it is whole again") {
    TargetMatch match;
    const K::EntityId shooter = match.AddPlayer(kBefore);
    // A rival just behind it: the broken target still stands between.
    const K::EntityId rival = match.AddPlayer({2.5F, 0.0F, 17.0F}, std::numbers::pi_v<float>);
    match.Run(2);
    const std::uint32_t whole = match.State().hp;
    match.Break(shooter);
    REQUIRE(match.State().brokenTick != 0);
    // The shot that broke it named it (the kill's marker reads it).
    CHECK_MESSAGE(match.Shot(shooter).target == kTarget, "[pvp-target-breaking-shot-named] the breaking shot names it");
    CHECK_MESSAGE(match.World().Get<PW::Shootable>(kTarget) == nullptr, "[pvp-target-broken-not-shootable] broken: not Shootable");
    CHECK_MESSAGE(match.World().Get<P::Collider>(kTarget) != nullptr, "[pvp-target-broken-collider] its collider stays");
    match.Tap(shooter, PW::kPressFire);
    const PW::ShotRecord& broken = match.Shot(shooter);
    CHECK(broken.kind == sim::ShotHitKind::World);
    CHECK_MESSAGE(broken.target == 0, "[pvp-target-broken-not-named] a shot at a broken target names nothing");
    CHECK_MESSAGE(broken.distance == doctest::Approx(kToNearFace).epsilon(1e-3), "[pvp-target-broken-stops] it still stops the shot");
    CHECK_MESSAGE(match.World().Get<PW::PlayerCombat>(rival)->hp == ShippedContent()->characters.Player().stats.maximumHp, "the rival behind is not hit");
    // Whole again after its reset time (3 s in the World's steps): Shootable from the frame it is whole, named and hit.
    const auto step = static_cast<std::uint64_t>(match.World().Resource<GYO::Engine::WorldTime::FixedTime>()->accumulator.Step());
    const std::uint64_t reset = match.State().brokenTick + sim::TicksFor(3.0, step);
    while (match.State().brokenTick != 0 && match.World().Resource<GYO::Engine::WorldTime::Tick>()->value <= reset) match.Run(1);
    REQUIRE(match.State() == (PW::TargetState{whole, 0}));
    CHECK_MESSAGE(match.World().Get<PW::Shootable>(kTarget) != nullptr, "[pvp-target-reset-shootable] whole again: Shootable at once");
    match.Tap(shooter, PW::kPressFire);
    CHECK_MESSAGE(match.Shot(shooter).target == kTarget, "[pvp-target-reset-named] whole again: a shot names it");
    CHECK(match.State().hp == whole - match.BodyHit(whole));
}

TEST_CASE("world: targets: two shots at one target in one step take twice, in the shooters' order") {
    TargetMatch match;
    // One before it, one beside it (looking along -X at its side).
    const K::EntityId a = match.AddPlayer(kBefore);
    const float west = -std::numbers::pi_v<float> / 2;
    const K::EntityId b = match.AddPlayer({4.5F, 0.0F, 16.0F}, west);
    match.Run(2);
    const std::uint32_t whole = match.State().hp;
    match.Press(a, PW::kPressFire);
    match.Press(b, PW::kPressFire, west);
    match.Run(4);
    REQUIRE(match.Shot(a).tick == match.Shot(b).tick);
    CHECK(match.Shot(a).target == kTarget);
    CHECK(match.Shot(b).target == kTarget);
    const std::uint32_t first = match.BodyHit(whole);
    CHECK_MESSAGE(match.State().hp == whole - first - match.BodyHit(whole - first), "[pvp-target-damage-each] each shot counts");
}

TEST_CASE("world: targets: the target is the arena's: an arena whose scene places none has none") {
    // The user's decision (map-is-map declaration 0.1): a scene object is the map's, whatever rules the match plays.
    TargetMatch bare(BareArena());
    CHECK_MESSAGE(bare.World().Get<PW::TargetState>(kTarget) == nullptr, "[pvp-map-is-map] an arena whose scene places no target has none");
}

TEST_CASE("world: targets: a target's data is checked; its picture is not compared") {
    std::string error;
    const auto target = [](const std::string& fields) {
        return R"({"version": 1, "id": "s", "objects": [{"id": 101, "set": "targets", "data": {"at": [1, 0, 1], "yaw": 0, )" + fields +
               R"(, "color": [0.5, 0.5, 0.5]}}]})";
    };
    const std::string plain = R"("size": [0.6, 1.8, 0.3], "health": 150, "reset_seconds": 3, "overhead": "engaged")";
    REQUIRE_MESSAGE(PW::ParseScene(target(plain), PW::SceneKinds(), PW::SceneTables{}, error).has_value(), error);
    CHECK(PW::ParseScene(target(plain + R"(, "name": "的")"), PW::SceneKinds(), PW::SceneTables{}, error).has_value());
    const auto refused = [&](const std::string& fields, const std::string& what) {
        CHECK_FALSE(PW::ParseScene(target(fields), PW::SceneKinds(), PW::SceneTables{}, error).has_value());
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-target-read] expected '" << what << "', read: " << error);
        CHECK_MESSAGE(error.find("id 101") != std::string::npos, error);
    };
    refused(R"("size": [0.6, 0, 0.3], "health": 150, "reset_seconds": 3, "overhead": "engaged")", "size is not three positive numbers");
    refused(R"("size": [0.6, 1.8, 0.3], "health": 0, "reset_seconds": 3, "overhead": "engaged")", "health is not 1 to 1000000 points");
    refused(R"("size": [0.6, 1.8, 0.3], "health": 1000001, "reset_seconds": 3, "overhead": "engaged")", "health is not 1 to 1000000 points");
    refused(R"("size": [0.6, 1.8, 0.3], "health": 1.5, "reset_seconds": 3, "overhead": "engaged")", "health");
    refused(R"("size": [0.6, 1.8, 0.3], "health": 150, "reset_seconds": -1, "overhead": "engaged")", "reset_seconds is negative");
    refused(R"("size": [0.6, 1.8, 0.3], "health": 150, "reset_seconds": 3, "overhead": "sometimes")", "overhead is not 'engaged' or 'always'");
    refused(plain + R"(, "name": ")" + std::string(65, 'a') + R"(")", "name is longer than 64 bytes");
    refused(plain + R"(, "hp": 1)", "a target takes no 'hp'");
    refused(R"("health": 150, "reset_seconds": 3, "overhead": "engaged")", "size");
    // The picture (name, when the bar shows, color) is the picture's: two ends whose targets differ only in it are
    // furnished alike; the box, the health and the reset time are not.
    const auto digest = [&](const std::string& text) {
        const auto scene = PW::ParseScene(text, PW::SceneKinds(), PW::SceneTables{}, error);
        REQUIRE_MESSAGE(scene.has_value(), error);
        return PW::SceneDigest(*scene);
    };
    std::string pictured = target(R"("size": [0.6, 1.8, 0.3], "health": 150, "reset_seconds": 3, "overhead": "always", "name": "的")");
    pictured.replace(pictured.find("[0.5, 0.5, 0.5]"), 15, "[0.9, 0.1, 0.1]");
    CHECK_MESSAGE(digest(pictured) == digest(target(plain)), "[pvp-target-picture-not-compared]");
    CHECK_MESSAGE(digest(target(R"("size": [0.6, 1.8, 0.3], "health": 151, "reset_seconds": 3, "overhead": "engaged")")) != digest(target(plain)),
                  "[pvp-target-compared] health");
    CHECK_MESSAGE(digest(target(R"("size": [0.6, 1.8, 0.3], "health": 150, "reset_seconds": 4, "overhead": "engaged")")) != digest(target(plain)),
                  "[pvp-target-compared] reset time");
    CHECK_MESSAGE(digest(target(R"("size": [0.7, 1.8, 0.3], "health": 150, "reset_seconds": 3, "overhead": "engaged")")) != digest(target(plain)),
                  "[pvp-target-compared] box");
}

TEST_CASE("world: targets: a Match and a Client: the target is attached before the start and its state reaches the Client") {
    Session session(1, 4, 0, ShippedContent(), {1}, 60, std::nullopt, nullptr, Survival());
    session.Frames(90);
    K::World& client = session.Client(0);
    REQUIRE(client.Resource<PW::ContentMismatch>()->kind == PW::MismatchKind::None);
    REQUIRE_MESSAGE(client.Get<PW::TargetState>(kTarget) != nullptr, "[pvp-target-match-client] the Client has the target's state");
    // The Match changes it: the Client is sent it (TargetState's codec).
    *session.Match().GetMut<PW::TargetState>(kTarget) = PW::TargetState{42'000, 7};
    session.Frames(30);
    CHECK_MESSAGE(*client.Get<PW::TargetState>(kTarget) == (PW::TargetState{42'000, 7}), "[pvp-target-match-client] the state reaches the Client");
}

TEST_CASE("world: targets: a punch is judged as a shot: a target within reach is named and takes the fists' body hit; a target between stops it") {
    // The empty hand holds the default weapon (the fists: 1.5 m).
    const auto fists = [](PW::GameRules const& rules) { return rules.weapons.at(rules.defaultWeapon).rules; };
    SUBCASE("a target within reach") {
        TargetMatch match;
        const K::EntityId puncher = match.AddPlayer({2.5F, 0.0F, 15.0F}, 0.0F, {});
        match.Run(2);
        const std::uint32_t whole = match.State().hp;
        match.Tap(puncher, PW::kPressFire);
        REQUIRE(match.World().Get<PW::PlayerCombat>(puncher)->shots == 1U);
        const PW::ShotRecord& shot = match.Shot(puncher);
        CHECK_MESSAGE(shot.kind == sim::ShotHitKind::World, "[pvp-punch-target] the world, no damage of its own");
        CHECK_MESSAGE(shot.target == kTarget, "[pvp-punch-target] names the Shootable it met");
        CHECK(shot.distance == doctest::Approx(0.85F).epsilon(1e-3));
        CHECK_MESSAGE(match.State().hp == whole - sim::ShotDamage(fists(*match.World().Resource<PW::GameRules>()), whole),
                      "[pvp-punch-target] the fists' body hit");
    }
    SUBCASE("a player within reach behind a target") {
        TargetMatch match;
        const K::EntityId puncher = match.AddPlayer({2.5F, 0.0F, 15.2F}, 0.0F, {});
        const K::EntityId rival = match.AddPlayer({2.5F, 0.0F, 16.6F}, std::numbers::pi_v<float>);
        match.Run(2);
        match.Tap(puncher, PW::kPressFire);
        REQUIRE(match.World().Get<PW::PlayerCombat>(puncher)->shots == 1U);
        CHECK_MESSAGE(match.Shot(puncher).target == kTarget, "[pvp-punch-blocked] the target between is met");
        CHECK_MESSAGE(match.World().Get<PW::PlayerCombat>(rival)->hp == ShippedContent()->characters.Player().stats.maximumHp,
                      "[pvp-punch-blocked] the player behind it is not struck");
    }
    SUBCASE("the same player within reach with nothing between") {
        TargetMatch match;
        const K::EntityId puncher = match.AddPlayer(kBefore, 0.0F, {});
        const K::EntityId rival = match.AddPlayer({2.5F, 0.0F, 14.4F}, std::numbers::pi_v<float>);
        match.Run(2);
        match.Tap(puncher, PW::kPressFire);
        CHECK_MESSAGE(match.Shot(puncher).target == rival, "[pvp-punch-blocked] struck when nothing is between");
        CHECK(match.World().Get<PW::PlayerCombat>(rival)->hp < ShippedContent()->characters.Player().stats.maximumHp);
    }
}
