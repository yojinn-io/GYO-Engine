// What a monster perceives, decides and does (world/MonsterMind.hpp; monster-brain declaration 10.1: B8 to B12), from
// outside: where it walks and how it turns, and by its brain's states what it saw and heard. How a brain decides without a
// World is BrainTests.cpp's. The brains are the tests' own but the shipped stalker.
#include <doctest/doctest.h>

#include "MonsterTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"

#include "engine/authority/Consistency.hpp"
#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

const std::string kHits = HitboxHead() + R"("shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]}]})";
std::string KindText(const std::string& speed) {
    return CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1},
        "movement": {"mode": "walk", "movement_speed": )" + speed + R"(, "step_height": 0.5, "turn_degrees_per_second": 240},
        "attacks": [{"name": "slam", "damage": 25, "reach_metres": 1, "arc_degrees": 60, "windup_seconds": 0.8, "recovery_seconds": 0.6, "cooldown_seconds": 2}],
        "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}]}, "remains_seconds": 0.5, "blocks": {"body": [1, 1, 1]},
        "moods": ["calm", "wary", "search", "hunt"]})";
}

// Stands where it was put. It says by its state what it perceived: struck comes before startled.
std::string WatchText(const std::string& id, const std::string& think, const std::string& hearing, const std::string& zones = "") {
    return R"({"version": 5, "id": ")" + id + R"(", "think_seconds": )" + think + R"(, "sight": {"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8})" + zones + R"(]}, "hearing": )" + hearing +
           R"(, "states": [
        {"name": "still", "do": {"action": "stand"},
         "to": [{"state": "struck", "when": [{"is": "hurt"}]}, {"state": "startled", "when": [{"is": "heard"}]}]},
        {"name": "startled", "do": {"action": "stand"}, "to": [{"state": "struck", "when": [{"is": "hurt"}]}]},
        {"name": "struck", "do": {"action": "stand"}}]})";
}
// Another temper of the same parts: it never comes nearer, only turns to whom it sees, and goes home once it is weak.
const std::string kSentryBrain = R"({"version": 5, "id": "sentry", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 8}]}, "hearing": 0, "states": [
    {"name": "guard", "choices": [
        {"name": "turn", "score": 1, "do": {"action": "face_target"}},
        {"name": "flee", "score": {"base": 0, "add": [{"of": "health_share", "from": [0.6, 0], "to": [0.4, 2]}]}, "do": {"action": "go", "to": "home"}}]}]})";

// Goes where it heard something and home again, and is all but blind.
const std::string kErrandBrain = R"({"version": 5, "id": "errand", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 1, "from_metres": 0, "to_metres": 0.1}]}, "hearing": 1, "states": [
    {"name": "wait", "do": {"action": "go", "to": "home"}, "to": [{"state": "go", "when": [{"is": "heard"}]}]},
    {"name": "go", "do": {"action": "go", "to": "last_known"}, "to": [{"state": "wait", "when": [{"is": "arrived"}]}]}]})";

// The shipped content with these brains, each with a spawn of its id on a body that walks.
const PW::GameContent& Minds() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        folder.Kind("walker", KindText("2.5"), kHits);
        folder.Kind("slow", KindText("1"), kHits);
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "walker", "slow"]})");
        folder.Write("brains/watch.json", WatchText("watch", "0.1", "1"));
        folder.Write("brains/dull.json", WatchText("dull", "0.1", "0.5"));
        folder.Write("brains/late.json", WatchText("late", "1", "1"));
        folder.Write("brains/wide.json", WatchText("wide", "0.1", "1", R"(, {"degrees": 360, "from_metres": 0, "to_metres": 1.5})"));
        folder.Write("brains/sentry.json", kSentryBrain);
        folder.Write("brains/errand.json", kErrandBrain);
        folder.Write("brains/brains.json", R"({"version": 1, "brains": ["stalker.json", "watch.json", "dull.json", "late.json", "wide.json", "sentry.json", "errand.json"]})");
        std::string list;
        const auto spawn = [&](const std::string& id, const std::string& character, const std::string& more) {
            folder.Write("spawns/" + id + ".json", R"({"version": 3, "id": ")" + id + R"(", "character": ")" + character + "\"" + more + "}");
            list += (list.empty() ? "\"" : ", \"") + id + ".json\"";
        };
        for (const char* id : {"stalker", "watch", "dull", "late", "wide", "errand"}) spawn(id, "walker", R"(, "brain": ")" + std::string(id) + "\"");
        spawn("sentry", "slow", R"(, "brain": "sentry")");
        spawn("none", "walker", "");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": [)" + list + "]}");
        folder.BareArena();
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        PW::GameContent copy = WithoutSurfaces(*ShippedContent());
        copy.characters = std::move(loaded->characters);
        copy.characterDigest = loaded->characterDigest;
        copy.brains = std::move(loaded->brains);
        copy.monsterSpawns = std::move(loaded->monsterSpawns);
        return copy;
    }();
    return content;
}
std::shared_ptr<PW::GameContent> Furnished(const std::string& objects) { return object_fps_pvp::test::Furnished(Minds(), objects); }

using Names = std::vector<std::string>;

// How often the mood of any monster was written.
struct MoodWrites final {
    static constexpr bool kInSummary = false;
    std::size_t written = 0;
};
K::SystemResult CountMoods(K::Query<K::Read<PW::MonsterMood>, K::Changed<PW::MonsterMood>> moods, K::ResMut<MoodWrites> writes) {
    moods.ForEach([&](const K::EntityId, const PW::MonsterMood&) { ++writes->written; });
    return {};
}
O::WorldDescription CountingMoods(O::WorldDescription world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<MoodWrites>({.name = "test.MoodWrites"});
        setup.Registrar().AddSystem<&CountMoods>(PW::FixedSystem("test.CountMoods", std::string(O::DefaultSchedules::postUpdate)));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(MoodWrites{});
            return {};
        });
    };
    return world;
}

} // namespace

TEST_CASE("world: minds: a monster sees a living player near enough before it, with no wall between their eyes") {
    MindMatch match(Furnished(Point(701, "watch", kHome, 0.0F)), {});
    const K::EntityId monster = match.Out(), player = match.shooter;
    CHECK_MESSAGE(match.Sees(monster, player, Around(5.0F, 0.0F)), "[mm-see]");
    CHECK_MESSAGE(match.Mind(monster).lastKnown.has_value(), "[mm-see] where");
    CHECK_MESSAGE(match.Sees(monster, player, Around(7.9F, 0.0F)), "[mm-see-far]");
    CHECK_MESSAGE(!match.Sees(monster, player, Around(8.1F, 0.0F)), "[mm-see-far]");
    CHECK_MESSAGE(match.Sees(monster, player, Around(3.0F, 58.0F)), "[mm-see-side]");
    CHECK_MESSAGE(match.Sees(monster, player, Around(3.0F, -58.0F)), "[mm-see-side]");
    CHECK_MESSAGE(!match.Sees(monster, player, Around(3.0F, 62.0F)), "[mm-see-side]");
    CHECK_MESSAGE(!match.Sees(monster, player, Around(3.0F, -62.0F)), "[mm-see-side]");
    CHECK_MESSAGE(!match.Sees(monster, player, Around(3.0F, 180.0F)), "[mm-see-side] behind it");
    match.Kill(player);
    CHECK_MESSAGE(!match.Sees(monster, player, Around(5.0F, 0.0F)), "[mm-see-dead]");
    // Its sides go by the way it is turned.
    MindMatch turned(Furnished(Point(701, "watch", kHome, 0.5F * kHalfTurn)), {});
    CHECK_MESSAGE(turned.Sees(turned.Out(), turned.shooter, Around(3.0F, 90.0F + 58.0F)), "[mm-see-turned]");
    CHECK_MESSAGE(!turned.Sees(turned.Out(), turned.shooter, Around(3.0F, 90.0F + 62.0F)), "[mm-see-turned]");
    CHECK_MESSAGE(!turned.Sees(turned.Out(), turned.shooter, Around(3.0F, -90.0F)), "[mm-see-turned] behind it");

    // Walls across x 3 to 7, two metres before it.
    MindMatch low(Furnished(Point(701, "watch", kHome, 0.0F)), {{{3.0F, 0.0F, 6.0F}, {7.0F, 1.2F, 6.2F}}});
    CHECK_MESSAGE(low.Sees(low.Out(), low.shooter, Around(5.0F, 0.0F)), "[mm-see-wall] over a low wall");
    CHECK_MESSAGE(!low.Sees(low.Out(), low.shooter, Around(5.0F, 0.0F), true), "[mm-see-wall] crouched behind it");
    MindMatch high(Furnished(Point(701, "watch", kHome, 0.0F)), {{{3.0F, 0.0F, 6.0F}, {7.0F, 3.0F, 6.2F}}});
    CHECK_MESSAGE(!high.Sees(high.Out(), high.shooter, Around(5.0F, 0.0F)), "[mm-see-wall] behind a high one");
    CHECK_MESSAGE(high.Sees(high.Out(), high.shooter, Around(6.0F, 50.0F)), "[mm-see-wall] beside it");
}

TEST_CASE("world: minds: over a low wall a monster sees one that walks crouched, and is shot by it; once it is still, neither") {
    auto content = Furnished(Point(701, "watch", kHome, 0.0F));
    content->characters.kinds[content->characters.player].bodySize.crouchEyeHeight = 1.0F;
    content->characters.kinds[content->characters.player].bodySize.crouchWalkEyeHeight = 1.25F;
    // Three metres before it, 1.2 m high: over the crouched eye, under the one that walks.
    MindMatch match(content, {{{0.0F, 0.0F, 7.0F}, {20.0F, 1.2F, 7.1F}}});
    const K::EntityId monster = match.Out(), player = match.shooter;
    // Along the wall or still, turned to the monster at the eye's own height.
    float side = 1.0F;
    const auto step = [&](const bool walks, const bool fires = false) {
        const Math::Vec3 feet = match.Body(player).feet;
        if (std::abs(feet.x - kHome.x) > 0.15F) side = feet.x > kHome.x ? 1.0F : -1.0F;
        PW::PlayerInput input = LookFrom({feet.x, 0.0F, feet.z}, {kHome.x, 0.0F, kHome.z});
        input.right = walks ? side : 0.0F;  // turned back along -Z its right is -X
        input.Hold(PW::kHoldCrouch, true);
        input.Press(PW::kPressFire, fires);
        match.Steer(player, input);
        match.Run(1);
    };
    const auto sees = [&](const bool walks) {
        match.World().GetMut<PW::MonsterBrain>(monster)->target = 0;
        match.World().GetMut<PW::MonsterBrain>(monster)->seesTarget = false;
        for (std::uint64_t i = 0; i < Ticks(0.1); ++i) step(walks);
        return match.Mind(monster).seesTarget;
    };
    const auto shoots = [&](const bool walks) {
        step(walks, true);
        const PW::ShotRecord shot = *match.World().Get<PW::ShotRecord>(player);
        REQUIRE_MESSAGE(shot.tick == TickOf(match.World()), "the premise: it fired in that step");
        return shot.target == monster;
    };
    match.Put(player, kHome + Math::Vec3{0.0F, 0.0F, 3.6F}, true);
    for (int i = 0; i < 40; ++i) step(false);
    CHECK_MESSAGE(!sees(false), "[mm-see-crouch-walk] still behind it");
    CHECK_MESSAGE(!shoots(false), "[pvp-crouch-eye-shot] into the wall");
    for (int i = 0; i < 40; ++i) step(true);
    CHECK_MESSAGE(sees(true), "[mm-see-crouch-walk] as it walks");
    CHECK_MESSAGE(shoots(true), "[pvp-crouch-eye-shot] over the wall");
    for (int i = 0; i < 40; ++i) step(false);
    CHECK_MESSAGE(!sees(false), "[mm-see-crouch-walk] still again");
    CHECK_MESSAGE(!shoots(false), "[pvp-crouch-eye-shot] into the wall again");
}

TEST_CASE("world: minds: a shut door hides a player, an open one does not") {
    const std::string door = R"({"id": 1, "set": "doors", "data": {"hinge": [4.5, 0.0, 6.0], "yaw": 0.0, "width": 1.0, "height": 2.1, "thickness": 0.1,
        "swing": 1.5707963, "open": false, "color": [0.55, 0.35, 0.2]}}, )";
    MindMatch match(Furnished(door + Point(701, "watch", kHome, 0.0F)), {});
    CHECK_MESSAGE(!match.Sees(match.Out(), match.shooter, Around(5.0F, 0.0F)), "[mm-see-door] shut");
    SetOnOff(match.World(), PW::SceneEntity(1), 1);
    match.Run(1);
    CHECK_MESSAGE(match.Sees(match.Out(), match.shooter, Around(5.0F, 0.0F)), "[mm-see-door] open");
}

TEST_CASE("world: minds: whom it sees it stays with, until he is behind it or a wall; then the nearest it sees") {
    MindMatch match(Furnished(Point(701, "watch", kHome, 0.0F)), {{{3.0F, 0.0F, 9.0F}, {7.0F, 3.0F, 9.2F}}});
    const K::EntityId monster = match.Out(), first = match.shooter;
    REQUIRE(match.Sees(monster, first, Around(4.0F, 0.0F)));
    match.Put(first, Around(3.0F, 180.0F));
    CHECK_MESSAGE(match.Still(monster) == 0U, "[mm-keep] stepped behind it");
    CHECK_MESSAGE(match.Mind(monster).target == first, "[mm-keep] it is after him still");
    CHECK_MESSAGE(OverGround(*match.Mind(monster).lastKnown, Around(4.0F, 0.0F)) < 0.01F, "[mm-keep] and does not know that he is there");
    MindMatch wide(Furnished(Point(701, "wide", kHome, 0.0F)), {});
    CHECK_MESSAGE(wide.Sees(wide.Out(), wide.shooter, Around(1.4F, 180.0F)), "[mm-keep] one whose sight says so sees behind it, near");
    CHECK_MESSAGE(!wide.Sees(wide.Out(), wide.shooter, Around(1.7F, 180.0F)), "[mm-keep]");
    match.Put(first, Around(4.0F, 0.0F));
    REQUIRE(match.Still(monster) == first);
    // Others, nearer and before it: it stays with the first. (The nearest has the highest id.)
    const K::EntityId second = match.AddPlayer(Around(3.0F, 0.0F)), third = match.AddPlayer(Around(2.0F, 0.0F));
    CHECK_MESSAGE(match.Still(monster) == first, "[mm-keep] one at a time");
    match.Put(first, Around(6.0F, 0.0F));
    CHECK_MESSAGE(match.Still(monster) == third, "[mm-nearest] the first is behind the wall");
    match.Put(first, Around(1.0F, 180.0F));
    CHECK_MESSAGE(match.Still(monster) == third, "[mm-keep]");
    match.Put(third, Around(6.0F, 0.0F));
    match.Put(second, Around(6.0F, 10.0F));
    CHECK_MESSAGE(match.Still(monster) == 0U, "[mm-lost] the first is behind it, not seen any more");
    CHECK_MESSAGE(match.Mind(monster).target == third, "[mm-lost] it is after the third still");
    CHECK_MESSAGE(OverGround(*match.Mind(monster).lastKnown, Around(2.0F, 0.0F)) < 0.01F, "[mm-lost] it knows where that was, not where it is");
    // As far as another: the lower id.
    match.Put(second, kHome + Math::Vec3{2.0F, 0.0F, 3.0F});
    match.Put(first, kHome + Math::Vec3{-2.0F, 0.0F, 3.0F});
    CHECK_MESSAGE(match.Still(monster) == first, "[mm-nearest] of equals the lowest id");
    // Dead, it is its target no more.
    match.Put(second, kAway);
    match.Kill(first);
    CHECK_MESSAGE(match.Still(monster) == 0U, "[mm-target-dead]");
    CHECK_MESSAGE(match.Mind(monster).target == 0U, "[mm-target-dead]");
}

TEST_CASE("world: minds: a shot is heard as far as its weapon's noise and its listener's hearing say, walls or not, and tells where it was fired") {
    // They look along +Z; the shooter is behind them, and shoots away from them.
    const auto after = [](const std::string& spawn, const float metres, const std::vector<PW::CarriedItem>* carried = nullptr) {
        const Math::Vec3 at{5.0F, 0.0F, 19.0F}, from{5.0F, 0.0F, 19.0F - metres};
        MindMatch match(Furnished(Point(701, spawn, at, 0.0F)), {{{0.0F, 0.0F, 18.0F}, {20.0F, 3.0F, 18.2F}}}, from);
        if (carried != nullptr) match.shooter = match.AddPlayer(from, 0.0F, *carried);
        match.Shoot(from + Math::Vec3{5.0F, 1.6F, 0.0F});
        match.Run(static_cast<int>(Ticks(0.1)));
        const std::optional<Math::Vec3> known = match.Mind(match.Out()).lastKnown;
        CHECK_MESSAGE(known.has_value() == (match.Doing(match.Out()) == "startled"), "[mm-hear]");
        if (known) CHECK_MESSAGE(OverGround(*known, from) < 0.01F, "[mm-hear] from where");
        return match.Doing(match.Out());
    };
    CHECK_MESSAGE(after("watch", 14.9F) == "startled", "[mm-hear] a Nailer's 15 m");
    CHECK_MESSAGE(after("watch", 15.1F) == "still", "[mm-hear]");
    CHECK_MESSAGE(after("dull", 7.4F) == "startled", "[mm-hear] half as well");
    CHECK_MESSAGE(after("dull", 7.6F) == "still", "[mm-hear]");
    const std::vector<PW::CarriedItem> nothing;
    CHECK_MESSAGE(after("watch", 2.0F, &nothing) == "still", "[mm-hear] nobody hears a punch");
}

TEST_CASE("world: minds: a shot that strikes it tells more than one it hears; whom it sees it is not turned from") {
    SUBCASE("struck, and then shots that are only heard, before it thinks again") {
        // It thinks once a second: just after it has, the shots of the next half second come before it does again.
        MindMatch match(Furnished(Point(701, "late", kHome, kHalfTurn)), {}, {5.0F, 0.0F, 9.0F});
        const K::EntityId monster = match.Out(), other = match.AddPlayer({12.0F, 0.0F, 9.0F});
        while (match.Doing(monster).empty()) match.Run(1);
        const PW::ShotRecord struck = match.Shoot({5.0F, 0.75F, 4.0F});
        REQUIRE(struck.target == monster);
        const Math::Vec3 from = match.Body(match.shooter).feet;
        match.Put(match.shooter, {1.0F, 0.0F, 15.0F});
        match.shooter = other;
        REQUIRE(match.Shoot({12.0F, 1.6F, 19.0F}).target == 0U);
        REQUIRE_MESSAGE(match.Doing(monster) == "still", "it has not thought since");
        CHECK_MESSAGE(OverGround(*match.Mind(monster).lastKnown, from) < 0.01F, "[mm-hurt] where the shot that struck it was fired, not where that player is");
        match.Run(static_cast<int>(Ticks(1.0)));
        CHECK_MESSAGE(match.Doing(monster) == "struck", "[mm-hurt] though it was not the last shot");
    }
    SUBCASE("one it sees") {
        MindMatch match(Furnished(Point(701, "watch", kHome, 0.0F)), {}, Around(5.0F, 0.0F));
        const K::EntityId monster = match.Out(), other = match.AddPlayer({5.0F, 0.0F, 1.0F});
        const K::EntityId seen = std::exchange(match.shooter, other);
        REQUIRE(match.Still(monster) == seen);
        REQUIRE(match.Shoot({5.0F, 0.75F, 4.0F}).target == monster);
        CHECK_MESSAGE(OverGround(*match.Mind(monster).lastKnown, match.Body(seen).feet) < 0.01F, "[mm-sees-first] where it goes stays");
        match.Run(static_cast<int>(Ticks(0.1)));
        CHECK_MESSAGE(match.Mind(monster).target == seen, "[mm-sees-first]");
        CHECK_MESSAGE(match.Doing(monster) == "struck", "[mm-told] its brain is told of the shot all the same");
    }
    SUBCASE("struck by two in one step") {
        MindMatch match(Furnished(Point(701, "late", kHome, kHalfTurn)), {}, {5.0F, 0.0F, 8.0F});
        const K::EntityId monster = match.Out(), far = match.AddPlayer({8.0F, 0.0F, 10.0F});
        const float eyes = match.World().Resource<PW::GameRules>()->characters.Player().bodySize.eyeHeight;
        const auto steer = [&](const bool fire) {
            for (const K::EntityId id : {match.shooter, far}) {
                PW::PlayerInput look = LookFrom(match.Body(id).feet + Math::Vec3{0.0F, eyes, 0.0F}, {5.0F, 0.75F, 4.0F});
                look.Press(PW::kPressFire, fire);
                match.Steer(id, look);
            }
        };
        steer(false);
        match.Run(14);
        steer(true);
        match.Run(1);
        for (const K::EntityId id : {match.shooter, far}) REQUIRE(match.World().Get<PW::ShotRecord>(id)->target == monster);
        CHECK_MESSAGE(OverGround(*match.Mind(monster).lastKnown, match.Body(match.shooter).feet) < 0.01F, "[mm-struck-nearest]");
    }
}

TEST_CASE("world: minds: the stalker suspects whom it sees, hunts him, stops short of it, looks about where it is once it has lost him, and goes home") {
    // (How it strikes whom it has come to is MonsterStrikeTests.cpp's.)
    MindMatch match(Furnished(Stalker(701, kHome, 0.0F)), {});
    const K::EntityId monster = match.Out();
    match.Disarm(monster);
    match.Run(32);
    CHECK_MESSAGE(match.Doing(monster) == "calm", "[mm-stalker]");
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, kHome) < 0.01F, "[mm-stalker] it stays");
    const Math::Vec3 prey = Around(6.0F, 40.0F);
    match.Put(match.shooter, prey);
    CHECK_MESSAGE(match.Deeds(monster, 5, 8.0) == (Names{"calm", "stare", "spot", "chase", "face"}), "[mm-stalker] it hunts");
    match.Run(static_cast<int>(Ticks(2.0)));
    const float apart = OverGround(match.Stood(monster).feet, prey);
    CHECK_MESSAGE(apart < 0.5F + 0.25F + 0.61F, "[mm-stalker] near: " << apart);
    CHECK_MESSAGE(apart > 0.5F + 0.25F + 0.2F, "[mm-stalker] and not in it: " << apart);
    const Math::Vec3 way = prey - match.Stood(monster).feet;
    CHECK_MESSAGE(std::abs(match.Stood(monster).yaw - std::atan2(way.x, way.z)) < 0.01F, "[mm-stalker] turned to it: " << match.Stood(monster).yaw);
    match.Put(match.shooter, kAway);
    match.Run(static_cast<int>(Ticks(0.1)));
    // (Without a surface it finds nowhere to go: each next place is where it stands. How often it looks is drawn.)
    const Names deeds = match.Deeds(monster, 100, 30.0);
    const auto leaves = std::ranges::find(deeds, "walk_off");
    REQUIRE_MESSAGE(deeds.front() == "gaze", "[mm-stalker] " << deeds.front());
    CHECK_MESSAGE(std::count(deeds.begin(), leaves, "look") > 1, "[mm-stalker] it looks for it");
    const auto other = std::find_if(deeds.begin(), leaves, [](const std::string& deed) { return deed != "gaze" && deed != "look" && deed != "go_a"; });
    CHECK_MESSAGE(other == leaves, "[mm-stalker] and does nothing else before it leaves");
    CHECK_MESSAGE(Names(leaves, deeds.end()) == (Names{"walk_off", "look_back", "calm"}), "[mm-stalker] it leaves, and looks back once");
    match.Run(static_cast<int>(Ticks(5.0)));
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, kHome) <= 0.26F, "[mm-stalker] home");
    CHECK_MESSAGE(std::abs(match.Stood(monster).yaw) < 0.01F, "[mm-stalker] and turned as it was: " << match.Stood(monster).yaw);
    CHECK_MESSAGE(match.Doing(monster) == "calm", "[mm-stalker]");
}

TEST_CASE("world: minds: a monster's mood is what its brain says of what it does, by its character's numbers, and written only as it changes") {
    // (Not a MindMatch: the count is the test's own System in the Match's World.)
    const auto content = Furnished(Stalker(701, kHome, 0.0F) + ", " + Point(702, "none", {1.0F, 0.0F, 1.0F}, 0.0F));
    PlayedMatch match(content, Survival(), 0, &CountingMoods);
    const K::EntityId player = match.AddPlayer(kAway);
    match.Run(static_cast<int>(Ticks(1.0)));
    const K::EntityId monster = match.World().Get<PW::MonsterSlot>(PW::SceneEntity(701))->monster;
    const K::EntityId mindless = match.World().Get<PW::MonsterSlot>(PW::SceneEntity(702))->monster;
    const auto number = [&](const char* name) { return sim::MoodNumber(content->characters.kinds.at(1).moods, name); };
    const auto mood = [&] { return match.World().Get<PW::MonsterMood>(monster)->mood; };
    const auto written = [&] { return match.World().Resource<MoodWrites>()->written; };
    REQUIRE((number("calm") != 0U && number("wary") != 0U && number("hunt") != 0U && number("search") != 0U));
    CHECK_MESSAGE(mood() == number("calm"), "[mv-mood]");
    CHECK_MESSAGE(written() == 1U, "[mv-mood-first] from when it is brought out: its first thought changed nothing");
    CHECK_MESSAGE(match.World().Get<PW::MonsterMood>(mindless) == nullptr, "[mv-mood] one without a brain has none");
    const std::size_t before = written();
    match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(written() == before, "[mv-mood-once] ten thoughts and nothing written");
    // It suspects whom it sees, hunts him, and then looks for him; each is told once, however much else it does.
    match.World().GetMut<PW::PlayerBody>(player)->feet = Around(6.0F, 0.0F);
    match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(mood() == number("wary"), "[mv-mood]");
    CHECK_MESSAGE(written() == before + 1U, "[mv-mood-once] " << written() - before);
    match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(mood() == number("hunt"), "[mv-mood]");
    CHECK_MESSAGE(written() == before + 2U, "[mv-mood-once] " << written() - before);
    // (A second out of sight, and the thought after it.)
    match.World().GetMut<PW::PlayerBody>(player)->feet = kAway;
    match.Run(static_cast<int>(Ticks(1.2)));
    CHECK_MESSAGE(mood() == number("search"), "[mv-mood]");
    CHECK_MESSAGE(written() == before + 3U, "[mv-mood-once] " << written() - before);
}

TEST_CASE("world: minds: a brain that names a mood its character has not is refused with the spawn's file") {
    const auto loads = [](const std::string& mood, std::string& error) {
        const ContentFolder folder;
        folder.BareArena();
        folder.Kind("walker", KindText("2.5"), kHits);
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "walker"]})");
        folder.Write("brains/stalker.json", R"({"version": 5, "id": "still", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8}]}, "hearing": 1, "states": [
            {"name": "calm", "mood": "calm", "do": {"action": "stand"}, "to": [{"state": "up", "when": [{"is": "heard"}]}]},
            {"name": "up", "mood": ")" + mood + R"(", "do": {"action": "stand"}}]})");
        folder.Write("spawns/walker.json", R"({"version": 3, "id": "hooded_spirit", "character": "walker", "brain": "still"})");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["walker.json"]})");
        return PW::LoadGameContent(folder.root.string(), error).has_value();
    };
    std::string error;
    CHECK_MESSAGE(loads("hunt", error), error);
    CHECK_FALSE_MESSAGE(loads("glad", error), "[mv-spawn-refused]");
    CHECK_MESSAGE(error.find("spawns/walker.json: brain 'still' names the mood 'glad', and character 'walker' has none of that name") != std::string::npos,
                  "[mv-spawn-refused] " << error);
}

TEST_CASE("world: minds: the stalker stares to where it heard a shot, then goes there; held by a block on the way it looks about where it is, and goes home") {
    const Math::Aabb block{{3.0F, 0.0F, 8.0F}, {7.0F, 2.0F, 12.0F}};
    MindMatch match(Furnished(Stalker(701, kHome, kHalfTurn)), {block}, {5.0F, 0.0F, 17.0F});
    const K::EntityId monster = match.Out();
    match.Shoot({5.0F, 1.6F, 19.9F});
    match.Put(match.shooter, kAway);
    CHECK_MESSAGE(match.Deeds(monster, 4, 14.0) == (Names{"calm", "stare", "check", "peer"}), "[mm-stuck]");
    const Math::Vec3 held = match.Stood(monster).feet;
    CHECK_MESSAGE((held.z > 7.4F && held.z < 7.51F), "[mm-stuck] at the block: " << held.z);
    CHECK_MESSAGE(match.Deeds(monster, 4, 14.0) == (Names{"peer", "walk_off", "look_back", "calm"}), "[mm-stuck]");
    match.Run(static_cast<int>(Ticks(5.0)));
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, kHome) <= 0.26F, "[mm-stuck] home");
    CHECK_MESSAGE(std::abs(std::abs(match.Stood(monster).yaw) - kHalfTurn) < 0.01F, "[mm-stuck] and turned as it was");
}

TEST_CASE("world: minds: it turns no faster than its kind does, on the spot until what it goes to is before it, looks into a shot at half its pace, and there to one side, the other and behind") {
    MindMatch match(Furnished(Stalker(701, kHome, kHalfTurn)), {}, {5.0F, 0.0F, 17.0F});
    const K::EntityId monster = match.Out();
    match.Shoot({5.0F, 1.6F, 19.9F});
    match.Put(match.shooter, kAway);
    float turned = 0.0F, round = 0.0F, looking = 0.0F, ahead = 0.0F;
    // Which way it stood still as it looked about, and for how many steps.
    std::vector<std::pair<float, std::uint64_t>> looks;
    bool backwards = false, lookedBack = false;
    for (std::uint64_t step = 0; step < Ticks(45.0); ++step) {
        const PW::MonsterBody before = match.Stood(monster);
        match.Run(1);
        const PW::MonsterBody now = match.Stood(monster);
        const float turn = std::abs(Math::WrapRadians(now.yaw - before.yaw));
        turned = std::max(turned, turn);
        if (match.Doing(monster) == "check") ahead = now.yaw;
        if (match.Doing(monster) == "peer") {
            round += turn;
            if (turn < 1e-5F) {
                if (looks.empty() || std::abs(Math::WrapRadians(now.yaw - looks.back().first)) > 0.01F) looks.push_back({now.yaw, 0U});
                ++looks.back().second;
            }
        }
        const float moved = OverGround(before.feet, now.feet);
        if (match.Doing(monster) == "check") looking = std::max(looking, moved);
        // Toward +Z, where the shot was, on the way there; and home toward -Z once it looked back, turned to +Z as it begins.
        lookedBack = lookedBack || match.Doing(monster) == "look_back";
        backwards = backwards || (match.Doing(monster) == "check" && now.feet.z < before.feet.z - 1e-4F) ||
                    (lookedBack && now.feet.z > before.feet.z + 1e-4F);
    }
    // By the second: Approx allows its epsilon of the number and of 1 more, which of one step's is half of it.
    CHECK_MESSAGE(64.0F * turned == doctest::Approx(240.0F * kDegree).epsilon(0.01), "[mm-turn] " << 64.0F * turned);
    REQUIRE((lookedBack && match.Doing(monster) == "calm"));
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, kHome) <= 0.26F, "[mm-turn] home");
    CHECK_MESSAGE(!backwards, "[mm-turn] it does not walk away from what it turns to");
    CHECK_MESSAGE(64.0F * looking == doctest::Approx(0.5F * 2.5F).epsilon(0.02), "[mn-pace] " << 64.0F * looking);
    CHECK_MESSAGE(round == doctest::Approx((70.0F + 140.0F + 110.0F) * kDegree).epsilon(0.03), "[mm-look-round] " << round);
    REQUIRE_MESSAGE(looks.size() == 3U, "[mn-look-about] " << looks.size());
    for (const auto& [look, degrees] : {std::pair{looks[0], -70.0F}, std::pair{looks[1], 70.0F}, std::pair{looks[2], 180.0F}}) {
        CHECK_MESSAGE(std::abs(Math::WrapRadians(look.first - ahead - degrees * kDegree)) < 0.02F, "[mn-look-about] " << degrees << ": " << look.first);
        // (The step it gets there in counts, and is not one it stands still in.)
        CHECK_MESSAGE(look.second + 1U >= Ticks(0.6), "[mn-look-about] " << degrees << " for " << look.second);
    }
}

TEST_CASE("world: minds: after whom it sees it goes as fast as its brain says of what its kind walks, and no faster") {
    MindMatch match(Furnished(Stalker(701, kHome, 0.0F)), {});
    const K::EntityId monster = match.Out();
    match.Put(match.shooter, Around(7.0F, 0.0F));
    float farthest = 0.0F;
    for (std::uint64_t step = 0; step < Ticks(6.0); ++step) {
        const Math::Vec3 before = match.Stood(monster).feet;
        match.Run(1);
        farthest = std::max(farthest, OverGround(before, match.Stood(monster).feet));
    }
    CHECK_MESSAGE(64.0F * farthest == doctest::Approx(1.5F * 2.5F).epsilon(0.02), "[mm-walk-speed] " << 64.0F * farthest);
}

TEST_CASE("world: minds: a monster is not hurt by a landing, and one that falls out of the arena dies by nobody's hand and comes again") {
    // A ledge 6 m up, and the ground under it as far as z 12; then nothing.
    auto content = Furnished(Stalker(701, {5.0F, 6.0F, 4.0F}, 0.0F, RespawnAfter(1.0)));
    content->arenas.front().floor.reset();
    MindMatch match(content, {{{0.0F, 5.0F, 0.0F}, {20.0F, 6.0F, 7.0F}}, {{0.0F, -1.0F, 7.0F}, {20.0F, 0.0F, 12.0F}}, {{0.0F, -1.0F, 16.0F}, {20.0F, 0.0F, 20.0F}}},
                    {5.0F, 0.0F, 17.0F});
    const K::EntityId monster = match.Out();
    match.World().GetMut<PW::MonsterBody>(monster)->feet = {5.0F, 6.0F, 4.0F};
    match.Put(match.shooter, {5.0F, 0.0F, 17.0F});
    match.Shoot({5.0F, 1.6F, 19.9F});
    match.Put(match.shooter, {19.0F, 0.0F, 19.0F});
    bool landed = false;
    std::uint64_t death = 0;
    for (int step = 0; step < 18 * 64 && death == 0; ++step) {
        match.Run(1);
        const PW::MonsterHealth& health = match.Health(monster);
        if (match.Stood(monster).feet.y < 0.1F && match.Stood(monster).feet.y > -0.01F) {
            landed = true;
            CHECK_MESSAGE(health.hp == 100'000U, "[mm-landing]");
        }
        death = health.deathTick;
    }
    CHECK_MESSAGE(landed, "[mm-landing] it came down on the ground");
    REQUIRE_MESSAGE(death != 0U, "[mm-fell-out]");
    CHECK_MESSAGE(match.Health(monster) == (PW::MonsterHealth{.hp = 0, .deathTick = death, .killer = 0}), "[mm-fell-out]");
    CHECK_MESSAGE(match.Stood(monster).feet.y < match.World().Resource<PW::GameRules>()->arena.killHeight, "[mm-fell-out] below the kill height");
    match.RunTo(death + Ticks(1.0) + 2);
    CHECK_MESSAGE((match.Out() != 0U && match.Out() != monster), "[mm-fell-out] the next one");
}

TEST_CASE("world: minds: one killed in the air comes down, and goes no farther") {
    MindMatch match(Furnished(Point(701, "errand", kHome, 0.0F)), {});
    const K::EntityId monster = match.Out();
    match.World().GetMut<PW::MonsterBrain>(monster)->lastKnown = Math::Vec3{5.0F, 0.0F, 12.0F};
    match.World().GetMut<PW::MonsterBrain>(monster)->heard = true;
    match.Run(24);
    REQUIRE(match.Doing(monster) == "go");
    match.World().GetMut<PW::MonsterBody>(monster)->feet.y = 0.5F;
    *match.World().GetMut<PW::MonsterHealth>(monster) = {.hp = 0, .deathTick = TickOf(match.World()), .killer = 0};
    const Math::Vec3 died = match.Stood(monster).feet;
    match.World().GetMut<PW::MonsterBrain>(monster)->heard = true;
    match.Run(28);
    REQUIRE_MESSAGE(match.World().Alive(monster), "its body stays half a second");
    CHECK_MESSAGE(match.Stood(monster).feet.y < 0.05F, "[mm-dead-falls] " << match.Stood(monster).feet.y);
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, died) < 0.001F, "[mm-dead-falls] it does not walk on");
    CHECK_MESSAGE(match.Mind(monster).heard, "[mm-dead-no-thought] nor think of what it heard");
}

TEST_CASE("world: minds: a brain that does not read stops the content, naming its file") {
    const auto refused = [](const std::string& file, const std::string& text, const std::string& why) {
        const ContentFolder folder;
        folder.BareArena();
        folder.Write(file, text);
        std::string error;
        CAPTURE(why);
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[mm-brain-refused]");
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mm-brain-refused] " << error);
    };
    refused("brains/stalker.json", R"({"version": 1})", "brains/stalker.json: unsupported version");
    refused("brains/brains.json", R"({"version": 1, "brains": ["stalker.json", "stalker.json"]})", "brains/stalker.json: another brain has the id 'stalker'");
    refused("brains/brains.json", R"({"version": 1, "brains": ["ghost.json"]})", "brains/ghost.json");
}

TEST_CASE("world: minds: shots are sensed before what moves the shooter and its weapon; a monster thinks after the players move, then walks") {
    MindMatch match(Furnished(Point(701, "watch", kHome, 0.0F)), {});
    const auto edges = match.World().Types().OrderGraph(O::DefaultSchedules::fixed);
    const auto declared = [&](const std::string& first, const std::string& second) {
        return std::any_of(edges.begin(), edges.end(), [&](const K::OrderEdge& edge) {
            return edge.first == first && edge.second == second && edge.source == K::OrderSource::Declared;
        });
    };
    CHECK_MESSAGE(declared("StrikePlayers", "SenseMonsters"), "[mm-order]");
    CHECK_MESSAGE(declared("SenseMonsters", "RespawnPlayers"), "[mm-order]");
    CHECK_MESSAGE(declared("SenseMonsters", "LeaveCorpses"), "[mm-order] and all of ItemMoveSet");
    CHECK_MESSAGE(declared("MovePlayers", "ThinkMonsters"), "[mm-order]");
    CHECK_MESSAGE(declared("SpawnMonsters", "ThinkMonsters"), "[mm-order]");
    CHECK_MESSAGE(declared("ThinkMonsters", "WalkMonsters"), "[mm-order]");
}

TEST_CASE("world: minds: before the start nothing is seen, heard or done; one without a brain never does anything") {
    MindMatch match(Furnished(Stalker(701, kHome, 0.0F) + ", " + Point(702, "none", {10.0F, 0.0F, 4.0F}, 0.0F)), {});
    const K::EntityId monster = match.Out(701), plain = match.Out(702);
    CHECK_MESSAGE((match.World().Get<PW::MonsterBrain>(plain) == nullptr && match.World().Get<PW::MonsterIntent>(plain) == nullptr &&
                   match.World().Get<PW::MonsterFooting>(plain) == nullptr),
                  "[mm-no-brain]");
    const std::uint64_t started = match.World().Resource<PW::MatchInfo>()->startTick;
    match.World().ResourceMut<PW::MatchInfo>()->startTick = ~std::uint64_t{0};
    match.Put(match.shooter, {7.5F, 0.0F, 8.0F});
    // (Off the ground: not even its weight moves it.)
    match.World().GetMut<PW::MonsterBody>(monster)->feet.y = 0.3F;
    const PW::MonsterBody before = match.Stood(monster);
    match.Run(64);
    // (Until it is certain of him takes longer than that: it has not begun to notice him.)
    CHECK_MESSAGE((!match.Mind(monster).seesTarget && match.Mind(monster).notices.empty()), "[mm-not-started]");
    CHECK_MESSAGE(match.Stood(monster) == before, "[mm-not-started]");
    match.World().ResourceMut<PW::MatchInfo>()->startTick = started;
    const PW::MonsterBody stood = match.Stood(plain);
    match.Shoot({10.0F, 0.75F, 4.0F});
    match.Run(128);
    CHECK_MESSAGE(match.Mind(monster).seesTarget, "[mm-not-started] then it is");
    CHECK_MESSAGE(!(match.Stood(monster) == before), "[mm-not-started]");
    CHECK_MESSAGE(match.Health(plain).hp == 75'000U, "[mm-no-brain] it was shot");
    CHECK_MESSAGE(match.Stood(plain) == stood, "[mm-no-brain] and stands");
}

TEST_CASE("world: minds: the same inputs give the same steps, and two monsters do not think in one step") {
    const auto play = [](std::vector<std::vector<std::uint64_t>>* thoughts) {
        MindMatch match(Furnished(Stalker(701, kHome, 0.0F) + ", " + Stalker(702, {8.0F, 0.0F, 4.0F}, 0.0F)), {});
        const std::vector<K::EntityId> monsters{match.Out(701), match.Out(702)};
        std::vector<std::uint64_t> digests;
        match.Put(match.shooter, {6.5F, 0.0F, 10.0F});
        PW::PlayerInput walk{.present = 1};
        walk.right = 0.3F;
        match.Steer(match.shooter, walk);
        for (int step = 0; step < 256; ++step) {
            match.Run(1);
            const auto digest = GYO::Engine::Authority::Digest(match.World());
            REQUIRE(static_cast<bool>(digest));
            digests.push_back(*digest);
            for (std::size_t i = 0; thoughts != nullptr && i < monsters.size(); ++i) {
                // It saw the player when it last thought.
                const std::uint64_t seen = match.Mind(monsters[i]).seenTick;
                if (seen != 0 && (thoughts->at(i).empty() || thoughts->at(i).back() != seen)) thoughts->at(i).push_back(seen);
            }
        }
        return digests;
    };
    std::vector<std::vector<std::uint64_t>> thoughts(2);
    const std::vector<std::uint64_t> once = play(&thoughts);
    CHECK_MESSAGE(play(nullptr) == once, "[mm-same]");
    for (const std::vector<std::uint64_t>& ticks : thoughts) {
        REQUIRE(ticks.size() > 10U);
        for (std::size_t i = 1; i < ticks.size(); ++i) CHECK_MESSAGE(ticks[i] - ticks[i - 1] == Ticks(0.1), "[mm-think-seconds]");
    }
    CHECK_MESSAGE(thoughts[0].front() % Ticks(0.1) != thoughts[1].front() % Ticks(0.1), "[mm-apart]");
}

TEST_CASE("world: minds: another temper is data alone: a sentry turns to whom it sees and never comes, and goes home once it is weak") {
    MindMatch match(Furnished(Point(701, "sentry", kHome, 0.0F)), {});
    const K::EntityId monster = match.Out();
    match.Put(match.shooter, Around(5.0F, 120.0F));
    match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(match.Doing(monster) == "turn", "[mm-second]");
    CHECK_MESSAGE(std::abs(match.Stood(monster).yaw - 120.0F * kDegree) < kDegree, "[mm-second] turned to it: " << match.Stood(monster).yaw);
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, kHome) < 0.01F, "[mm-second] it does not come");
    match.World().GetMut<PW::MonsterBody>(monster)->feet = Around(3.0F, 0.0F);
    match.World().GetMut<PW::MonsterHealth>(monster)->hp = 55'000;
    match.Run(static_cast<int>(Ticks(0.5)));
    CHECK_MESSAGE(match.Doing(monster) == "turn", "[mm-second] not weak enough");
    match.World().GetMut<PW::MonsterHealth>(monster)->hp = 45'000;
    match.Run(static_cast<int>(Ticks(5.0)));
    CHECK_MESSAGE(match.Doing(monster) == "flee", "[mm-second]");
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, kHome) <= 0.26F, "[mm-second] home");
}

TEST_CASE("world: minds: two Clients see a monster walk where the Match has it, and have nothing of its mind") {
    const auto content = Furnished(Point(701, "errand", {10.0F, 0.0F, 4.0F}, 0.0F));
    Session session(2, 4, 0, content, {}, 60, std::nullopt, content, Survival());
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId monster = match.Get<PW::MonsterSlot>(PW::SceneEntity(701))->monster;
    // It goes to a place it was told of, and home again.
    match.GetMut<PW::MonsterBrain>(monster)->lastKnown = Math::Vec3{10.0F, 0.0F, 7.0F};
    match.GetMut<PW::MonsterBrain>(monster)->heard = true;
    float farthest = 0.0F;
    for (int frame = 0; frame < 240; ++frame) {
        session.Frames(1);
        farthest = std::max(farthest, OverGround(match.Get<PW::MonsterBody>(monster)->feet, {10.0F, 0.0F, 4.0F}));
    }
    REQUIRE_MESSAGE(farthest > 2.7F, "it went there: " << farthest);
    session.Frames(600);
    REQUIRE_MESSAGE(OverGround(match.Get<PW::MonsterBody>(monster)->feet, {10.0F, 0.0F, 4.0F}) <= 0.26F, "and home");
    for (std::size_t client = 0; client < 2; ++client) {
        K::World& seen = session.Client(client);
        REQUIRE(seen.Get<PW::MonsterBody>(monster) != nullptr);
        CHECK_MESSAGE(*seen.Get<PW::MonsterBody>(monster) == *match.Get<PW::MonsterBody>(monster), "[mm-clients]");
        CHECK_MESSAGE(seen.Get<PW::MonsterBrain>(monster) == nullptr, "[mm-clients] its mind is the Match's alone");
    }
}
