// The areas a monster keeps to (world/Areas.hpp) and the part of one that stands in the way (world/Sight.hpp's
// MonsterSolid; pvp-boss declaration 10.2: A2 to A5), from outside: whom it knows of, who may walk where, and that
// nothing else meets the part. The kinds are the tests' own; the last tests play the shipped hall as its files say it.
#include <doctest/doctest.h>

#include "ItemTestSupport.hpp"
#include "MonsterTestSupport.hpp"
#include "SearchTestSupport.hpp"

#include "object_fps_pvp/world/Areas.hpp"
#include "object_fps_pvp/world/BodyHits.hpp"
#include "object_fps_pvp/world/MonsterLoot.hpp"
#include "object_fps_pvp/world/MonsterParts.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace C = object_fps_pvp::character;
namespace sim = object_fps_pvp::sim;

constexpr float kHalfTrunk = 0.75F;
const std::string kTap = R"({"name": "tap", "damage": 10, "radius_metres": 1, "height_metres": 2, "reach_metres": 6,
    "windup_seconds": 0.5, "recovery_seconds": 0.5, "cooldown_seconds": 1.5,
    "moves": [{"part": "arm", "landing": 1, "offset": [0, 1, 0], "above_metres": 1, "drop_seconds": 0.25, "return_seconds": 0.25}]})";
// A trunk that is as wide as it is deep, and an arm. more: other members of its file.
std::string TrunkText(const std::string& more) {
    return CharacterHead() + R"("body": {"height": 3, "radius": 0.75, "eye_height": 2}, "attacks": [)" + kTap + R"(], "health": {"maximum_hp": 1000,
        "parts": [{"name": "trunk", "permille": 1000, "color": [1, 1, 1]}, {"name": "arm", "permille": 500, "color": [1, 1, 1]}]}, "remains_seconds": 2, "corpse_slots": 4,
        "corpse_name": {"line": "character.trunk.corpse_name", "text": "幹の残骸"})" + more + "}";
}
const std::string kTrunkHits = HitboxHead() + R"("shapes": [{"part": "trunk", "kind": "box", "offset": [0, 1.5, 0], "half": [0.75, 1.5, 0.75]},
    {"part": "arm", "kind": "box", "offset": [1.2, 1.5, 0], "half": [0.2, 0.2, 0.2]}]})";
// Deals its one attack whenever it may.
const std::string kDeals = R"({"version": 4, "id": "deals", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 20}]}, "hearing": 1, "states": [
    {"name": "guard", "choices": [{"name": "deal", "score": 1, "when": [{"is": "attack_ready", "attack": "tap"}], "do": {"action": "attack", "attack": "tap"}},
        {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})";
// Says by its state what it perceived, and does nothing.
const std::string kWatches = R"({"version": 4, "id": "watches", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 20}]}, "hearing": 1, "states": [
    {"name": "still", "do": {"action": "stand"},
     "to": [{"state": "struck", "when": [{"is": "hurt"}]}, {"state": "startled", "when": [{"is": "heard"}]}]},
    {"name": "startled", "do": {"action": "stand"}, "to": [{"state": "struck", "when": [{"is": "hurt"}]}]},
    {"name": "struck", "do": {"action": "stand"}}]})";
const std::string kSolid = R"(, "solid_part": "trunk")";

// solid and open are one kind but for the part that stands in the way; screen shows its health on the screen.
const PW::GameContent& Kinds() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        folder.Kind("solid", TrunkText(kSolid), kTrunkHits);
        folder.Kind("open", TrunkText(""), kTrunkHits);
        folder.Kind("screen", TrunkText(R"(, "health_bar": "screen", "name": {"line": "character.screen.name", "text": "幹"})"), kTrunkHits);
        folder.Characters({"player", "solid", "open", "screen"});
        folder.Write("brains/deals.json", kDeals);
        folder.Write("brains/watches.json", kWatches);
        folder.Write("brains/brains.json", R"({"version": 1, "brains": ["deals.json", "watches.json"]})");
        folder.Write("loot/known.json", R"({"version": 1, "id": "known", "pools": [
            {"rolls": [1, 1], "entries": [{"weight": 1, "item": "nail_ammo", "count": [25, 25]}]}, {"rolls": [1, 1], "entries": [{"weight": 1, "item": "pack_basic"}]},
            {"rolls": [1, 1], "entries": [{"weight": 1, "item": "nail_ammo", "count": [5, 5]}]}]})");
        folder.Write("loot/loot.json", R"({"version": 1, "tables": ["known.json"]})");
        std::string list;
        const auto spawn = [&](const std::string& id, const std::string& character, const std::string& more) {
            folder.Write("spawns/" + id + ".json", R"({"version": 3, "id": ")" + id + R"(", "character": ")" + character + "\"" + more + "}");
            list += (list.empty() ? "\"" : ", \"") + id + ".json\"";
        };
        for (const char* kind : {"solid", "open"}) {
            const std::string name(kind);
            spawn(name, name, "");
            spawn(name + "_deals", name, R"(, "brain": "deals")");
            spawn(name + "_ground", name, R"(, "loot": {"table": "known", "to": "ground"})");
            spawn(name + "_corpse", name, R"(, "loot": {"table": "known", "to": "corpse"})");
        }
        spawn("watches", "open", R"(, "brain": "watches")");
        spawn("screen", "screen", "");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": [)" + list + "]}");
        folder.BareArena();
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        return std::move(*loaded);
    }();
    return content;
}
std::string AreaObject(const int id, const Math::Vec3& at, const Math::Vec3& size, const float yaw = 0.0F) {
    return R"({"id": )" + std::to_string(id) + R"(, "set": "areas", "data": {"at": )" + At(at) + R"(, "yaw": )" + std::to_string(yaw) + R"(, "size": )" + At(size) + "}}";
}
// Round kHome: x 1 to 9, z 0 to 8.
const std::string kRoom = AreaObject(1101, {5.0F, 0.0F, 4.0F}, {8.0F, 4.0F, 8.0F});
constexpr Math::Vec3 kInside{5.0F, 0.0F, 7.7F}, kOutside{5.0F, 0.0F, 8.3F};
std::string Alone(const std::string& spawn, const float yaw = 0.0F) { return Point(701, spawn, kHome, yaw); }
std::string Joined(const std::string& a, const std::string& b) { return a + ", " + b; }

struct AreaMatch : MindMatch {
    K::EntityId monster = 0;
    explicit AreaMatch(const std::string& objects, const Math::Vec3& from = kAway) : MindMatch(Furnished(Kinds(), objects), {}, from) { monster = Out(); }
    // The step it next begins an attack in (0: none within so long).
    std::uint64_t Begins(const double within) {
        const std::uint64_t before = World().Get<PW::MonsterAct>(monster)->since;
        for (std::uint64_t step = 0; step < Ticks(within); ++step) {
            Run(1);
            if (const std::uint64_t since = World().Get<PW::MonsterAct>(monster)->since; since != before) return since;
        }
        return 0;
    }
};
} // namespace

TEST_CASE("world: areas: a monster of one sees, hears and aims at nobody outside, and knows them once they step in") {
    {
        AreaMatch match(Joined(Alone("solid_deals"), kRoom));
        const K::EntityId prey = match.AddPlayer(kOutside);
        CHECK_MESSAGE(match.Begins(2.0) == 0U, "[boss-area-aim]");
        CHECK_MESSAGE(!match.Mind(match.monster).seesTarget, "[boss-area-see]");
        match.Put(prey, kInside);
        CHECK_MESSAGE(match.Begins(1.0) != 0U, "[boss-area-in]");
        CHECK_MESSAGE(match.Mind(match.monster).target == prey, "[boss-area-in]");
        // Gone out again, it is let go of.
        match.Put(prey, kOutside);
        match.Run(static_cast<int>(Ticks(1.2)));
        CHECK_MESSAGE(!match.Mind(match.monster).seesTarget, "[boss-area-see] out again");
        CHECK_MESSAGE(match.Begins(3.0) == 0U, "[boss-area-aim] out again");
    }
    for (const bool room : {true, false}) {
        CAPTURE(room);
        const std::string objects = room ? Joined(Alone("watches"), kRoom) : Alone("watches");
        const Math::Vec3 aside = kHome + Math::Vec3{-3.5F, 2.5F, 0.0F}, trunk = kHome + Math::Vec3{0.0F, 1.5F, 0.0F};
        for (const Math::Vec3& from : {kOutside, kInside}) {
            const bool known = !room || from.z == kInside.z;
            AreaMatch heard(objects, from);
            heard.Shoot(aside);
            heard.Run(static_cast<int>(Ticks(0.2)));
            CHECK_MESSAGE(heard.Doing(heard.monster) == (known ? "startled" : "still"), "[boss-area-hear]");
            AreaMatch struck(objects, from);
            REQUIRE(struck.Shoot(trunk).target == struck.monster);
            struck.Run(static_cast<int>(Ticks(0.2)));
            CHECK_MESSAGE(struck.Health(struck.monster).hp < 1'000'000U, "[boss-area-hurt] it is hurt all the same");
            CHECK_MESSAGE(struck.Doing(struck.monster) == (known ? "struck" : "still"), "[boss-area-hurt]");
        }
    }
}

TEST_CASE("world: areas: two side by side have a monster each, which know of their own; one in none knows of all") {
    // The third stands past both, and sees as far as they do.
    AreaMatch match(Alone("watches") + ", " + Point(702, "watches", {14.0F, 0.0F, 4.0F}, 0.0F) + ", " + Point(703, "watches", {9.0F, 0.0F, 14.0F}, 0.0F) + ", " +
                    kRoom + ", " + AreaObject(1102, {14.0F, 0.0F, 4.0F}, {10.0F, 4.0F, 8.0F}));
    const K::EntityId player = match.AddPlayer(kAway);
    match.Kill(match.shooter);
    const auto seen = [&](const Math::Vec3& at) {
        match.Put(player, at);
        match.Run(static_cast<int>(Ticks(0.3)));
        std::vector<bool> by;
        for (const std::uint32_t point : {701U, 702U, 703U}) by.push_back(match.Mind(match.Out(point)).seesTarget);
        return by;
    };
    CHECK_MESSAGE(seen({8.5F, 0.0F, 6.0F}) == (std::vector<bool>{true, false, true}), "[boss-area-two]");
    CHECK_MESSAGE(seen({9.5F, 0.0F, 6.0F}) == (std::vector<bool>{false, true, true}), "[boss-area-two]");
    CHECK_MESSAGE(seen({9.0F, 0.0F, 10.0F}) == (std::vector<bool>{false, false, true}), "[boss-area-two] in neither");
}

TEST_CASE("world: areas: a place is in one up to its sides, as it is turned; boxes that only touch do not overlap") {
    const PW::Area turned{{2.0F, 1.0F, 3.0F}, 0.5F * kHalfTurn, {4.0F, 2.0F, 1.0F}};
    // (A quarter turn: its width along Z.)
    CHECK_MESSAGE(turned.Holds({2.4F, 1.0F, 4.9F}), "[boss-area-holds]");
    CHECK_MESSAGE(!turned.Holds({2.6F, 1.0F, 3.0F}), "[boss-area-holds]");
    CHECK_MESSAGE(!turned.Holds({2.0F, 1.0F, 5.1F}), "[boss-area-holds]");
    CHECK_MESSAGE(!turned.Holds({2.0F, 3.1F, 3.0F}), "[boss-area-holds] over it");
    CHECK_MESSAGE(!turned.Holds({2.0F, 0.9F, 3.0F}), "[boss-area-holds] under it");
    CHECK_MESSAGE(turned.Holds({2.0F, 3.0F, 3.0F}), "[boss-area-holds] at its top");
    CHECK_MESSAGE(turned.Holds({2.0F, 1.0F, 3.0F}), "[boss-area-holds] at its bottom");
    // Turned by a sixth of a half turn, a long one goes one way over the ground and not the way mirrored.
    const float slant = kHalfTurn / 6.0F, alongX = 3.5F * std::cos(slant), alongZ = 3.5F * std::sin(slant);
    const PW::Area slanted{{0.0F, 0.0F, 0.0F}, slant, {8.0F, 2.0F, 1.0F}};
    for (const float end : {1.0F, -1.0F}) {
        CHECK_MESSAGE(slanted.Holds({end * alongX, 1.0F, -end * alongZ}), "[boss-area-slanted]");
        CHECK_MESSAGE(!slanted.Holds({end * alongX, 1.0F, end * alongZ}), "[boss-area-slanted] mirrored");
    }
    const PW::Area room{{0.0F, 0.0F, 0.0F}, 0.0F, {4.0F, 3.0F, 4.0F}};
    const auto overlap = [&](const PW::Area& other) {
        const bool one = PW::Overlap(room, other);
        CHECK_MESSAGE(one == PW::Overlap(other, room), "[boss-area-overlap] either way");
        return one;
    };
    CHECK_MESSAGE(!overlap({{4.0F, 0.0F, 0.0F}, 0.0F, {4.0F, 3.0F, 4.0F}}), "[boss-area-overlap] beside it");
    CHECK_MESSAGE(!overlap({{0.0F, 3.0F, 0.0F}, 0.0F, {4.0F, 3.0F, 4.0F}}), "[boss-area-overlap] over it");
    CHECK_MESSAGE(overlap({{3.9F, 0.0F, 0.0F}, 0.0F, {4.0F, 3.0F, 4.0F}}), "[boss-area-overlap]");
    CHECK_MESSAGE(overlap({{0.0F, 1.0F, 0.0F}, 0.3F, {1.0F, 1.0F, 1.0F}}), "[boss-area-overlap] all of one in the other");
    // Turned by an eighth, a corner points at the room's corner: its sides are apart though the boxes around them are not.
    CHECK_MESSAGE(!overlap({{3.5F, 0.0F, 3.5F}, 0.25F * kHalfTurn, {4.0F, 3.0F, 2.0F}}), "[boss-area-overlap] past its corner");
    CHECK_MESSAGE(overlap({{3.2F, 0.0F, 0.0F}, 0.25F * kHalfTurn, {2.0F, 3.0F, 2.0F}}), "[boss-area-overlap] its corner in a side");
}

TEST_CASE("world: areas: a scene with two that overlap, one without a size, or a bar on the screen in none, is refused; they are in its digest") {
    // Read, and looked over as a whole (LinkScene), as the game's loader does.
    const auto linked = [](const std::string& objects, std::string& error) {
        auto scene = Read(Kinds(), Room(objects), error);
        if (!scene) return scene;
        if (const auto problem = PW::LinkScene(*scene, Kinds().kinds, PW::SceneSite{Kinds().arenas.front(), Kinds().characters.Player().bodySize})) {
            error = problem->detail;
            scene.reset();
        }
        return scene;
    };
    const auto refused = [&](const std::string& objects, const std::string& why) {
        std::string error;
        CHECK_FALSE_MESSAGE(linked(objects, error).has_value(), "[boss-area-refused] " << why);
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[boss-area-refused] " << error);
    };
    const auto digest = [&](const std::string& objects) {
        std::string error;
        const auto scene = linked(objects, error);
        REQUIRE_MESSAGE(scene.has_value(), "[boss-area-read] " << error);
        return PW::SceneDigest(*scene);
    };
    refused(Joined(kRoom, AreaObject(1102, {12.5F, 0.0F, 4.0F}, {8.0F, 4.0F, 8.0F})), "1101");
    refused(Joined(kRoom, AreaObject(1102, {10.0F, 0.0F, 4.0F}, {2.0F, 4.0F, 2.0F}, 0.25F * kHalfTurn)), "1101");
    for (const Math::Vec3& size : {Math::Vec3{0.0F, 4.0F, 8.0F}, Math::Vec3{8.0F, -1.0F, 8.0F}}) refused(AreaObject(1101, {5.0F, 0.0F, 4.0F}, size), "size");
    refused(Alone("screen"), "on the screen");
    refused(Joined(Point(701, "screen", kOutside, 0.0F), kRoom), "on the screen");
    const std::uint64_t base = digest(Joined(Alone("screen"), kRoom));
    CHECK_MESSAGE(digest(Joined(kRoom, AreaObject(1102, {13.0F, 0.0F, 4.0F}, {8.0F, 4.0F, 8.0F}))) != 0U, "[boss-area-read] side by side");
    CHECK_MESSAGE(digest(Joined(Alone("screen"), AreaObject(1101, {5.0F, 0.0F, 4.0F}, {8.0F, 4.0F, 7.0F}))) != base, "[boss-area-digest] its size");
    CHECK_MESSAGE(digest(Joined(Alone("screen"), AreaObject(1101, {5.0F, 0.0F, 4.5F}, {8.0F, 4.0F, 8.0F}))) != base, "[boss-area-digest] its place");
    CHECK_MESSAGE(digest(Joined(Alone("screen"), AreaObject(1101, {5.0F, 0.0F, 4.0F}, {8.0F, 4.0F, 8.0F}, 0.1F))) != base, "[boss-area-digest] its turn");
}

TEST_CASE("world: solid part: what is shot, what it strikes and where its things fall are as without it") {
    // One after another at it from near and far, at each part and beside it; what it did to whom it is after meanwhile.
    const auto fight = [](const std::string& kind) {
        AreaMatch match(Alone(kind + "_deals"));
        const K::EntityId prey = match.AddPlayer(Around(3.0F, 200.0F));
        // (It is after the prey before the shooter comes near.)
        match.Run(static_cast<int>(Ticks(0.2)));
        REQUIRE(match.Mind(match.monster).target == prey);
        std::vector<PW::ShotRecord> shots;
        for (const Math::Vec3& from : {Around(1.2F, 0.0F), Around(5.0F, 30.0F), Around(9.0F, 45.0F)}) {
            match.Put(match.shooter, from);
            for (const Math::Vec3& at : {Math::Vec3{0.0F, 1.5F, 0.0F}, Math::Vec3{1.2F, 1.5F, 0.0F}, Math::Vec3{-0.8F, 1.0F, 0.0F}, Math::Vec3{0.7F, 2.9F, 0.7F}}) {
                match.Put(match.shooter, from);
                shots.push_back(match.Shoot(kHome + at));
            }
        }
        return std::tuple{shots, match.Combat(prey).hp, match.Health(match.monster).hp, *match.World().Get<PW::MonsterAct>(match.monster)};
    };
    const auto solid = fight("solid"), open = fight("open");
    CHECK_MESSAGE(std::get<0>(solid) == std::get<0>(open), "[boss-solid-shots]");
    CHECK_MESSAGE(std::get<1>(solid) == std::get<1>(open), "[boss-solid-strikes]");
    CHECK_MESSAGE(std::get<2>(solid) == std::get<2>(open), "[boss-solid-shots] what it lost");
    CHECK_MESSAGE(std::get<3>(solid) == std::get<3>(open), "[boss-solid-strikes] when, and where it lands");
    REQUIRE(std::get<1>(open) < Kinds().characters.Player().stats.maximumHp);
    REQUIRE(std::count_if(std::get<0>(open).begin(), std::get<0>(open).end(), [](const PW::ShotRecord& shot) { return shot.target != 0; }) > 6);
    // What it leaves, on the ground round its feet and as a corpse: not on the top of its box.
    const auto leaves = [](const std::string& spawn) {
        AreaMatch match(Alone(spawn));
        *match.World().GetMut<PW::MonsterHealth>(match.monster) = PW::MonsterHealth{.hp = 0, .deathTick = TickOf(match.World())};
        match.Run(2);
        std::vector<Math::Vec3> places;
        for (const K::EntityId id : match.World().Keys<PW::OnGround>()) places.push_back(match.World().Get<PW::OnGround>(id)->position);
        for (const K::EntityId id : match.World().Keys<PW::Corpse>()) places.push_back(match.World().Get<PW::Corpse>(id)->at);
        std::sort(places.begin(), places.end(), [](const Math::Vec3& a, const Math::Vec3& b) { return std::pair{a.x, a.z} < std::pair{b.x, b.z}; });
        return places;
    };
    for (const std::string left : {"_ground", "_corpse"}) {
        CAPTURE(left);
        const auto of = leaves("solid" + left), as = leaves("open" + left);
        REQUIRE(of.size() == (left == "_ground" ? 3U : 1U));
        REQUIRE(of.size() == as.size());
        for (std::size_t i = 0; i < of.size(); ++i) {
            CHECK_MESSAGE(Math::Distance(of[i], as[i]) < 1e-4F, "[boss-solid-loot]");
            CHECK_MESSAGE(std::abs(of[i].y) < 0.01F, "[boss-solid-loot] on the ground");
        }
    }
    // Another, dead beside it: what would fall into its box lies at the dead one's feet.
    const Math::Vec3 beside = kHome + Math::Vec3{0.0F, 0.0F, kHalfTrunk + 0.4F};
    MindMatch match(Furnished(Kinds(), Joined(Alone("solid"), Point(702, "open_ground", beside, 0.0F))), {}, kAway);
    match.Run(2);
    for (const K::EntityId id : match.World().Keys<PW::MonsterDrop>()) {
        *match.World().GetMut<PW::MonsterHealth>(id) = PW::MonsterHealth{.hp = 0, .deathTick = TickOf(match.World())};
    }
    match.Run(2);
    const auto lying = match.World().Keys<PW::OnGround>();
    REQUIRE(lying.size() == 3U);
    float nearest = 9.0F;
    for (const K::EntityId id : lying) nearest = std::min(nearest, std::abs(match.World().Get<PW::OnGround>(id)->position.z - kHome.z));
    CHECK_MESSAGE(nearest > kHalfTrunk, "[boss-solid-loot-beside] " << nearest);
}

TEST_CASE("world: solid part: a shot judged where its shooter saw the monster goes through the box that stands now") {
    // One with a solid part does not walk: in a game it was where it is. Here its body is moved, and its box stays, to tell
    // the two: the shot's way is through the box, to where the body was, and nowhere near where it is.
    MindMatch match(Rewinding(300, Furnished(Kinds(), Alone("solid"))), {}, kHome + Math::Vec3{0.0F, 0.0F, 8.0F});
    const K::EntityId monster = match.Out();
    const auto stands = [&](const Math::Vec3& off, const int steps) {
        match.World().GetMut<PW::MonsterBody>(monster)->feet = kHome + off;
        match.Run(steps);
    };
    const Math::Vec3 behind{0.0F, 0.0F, -3.0F};
    stands(behind, 14);
    const std::uint64_t seen = TickOf(match.World());
    stands({4.0F, 0.0F, 0.0F}, 5);
    REQUIRE(match.World().Get<PW::MonsterSolid>(monster) != nullptr);
    REQUIRE(match.World().Get<GYO::Engine::Transform::Transform>(monster)->translation.z == doctest::Approx(kHome.z));
    const PW::ShotRecord shot = match.FireSeeing(match.shooter, kHome + behind + Math::Vec3{0.0F, 1.5F, 0.0F}, static_cast<double>(seen));
    CHECK_MESSAGE(shot.target == monster, "[boss-solid-seen]");
    CHECK_MESSAGE(shot.distance > 9.0F, "[boss-solid-seen] at the body, past the box " << shot.distance);
}

TEST_CASE("world: solid part: what is dropped against it lies at the player's feet, and nothing behind it is used through it") {
    for (const bool solid : {true, false}) {
        CAPTURE(solid);
        const std::string kind = solid ? "solid" : "open";
        // A chest behind it, from where the player stands before it.
        const std::string chest = R"({"id": 801, "set": "chests", "data": {"at": [5, 0, 5.3], "yaw": 0, "size": [1, 1, 0.6], "color": [0.4, 0.3, 0.2], "reach": 9,
            "slots": 4, "table": "known"}})";
        SearchMatch match(Furnished(Kinds(), Joined(Alone(kind), chest)));
        const Math::Vec3 feet = kHome - Math::Vec3{0.0F, 0.0F, kHalfTrunk + 0.3F};
        const K::EntityId player = match.Carrying({{"nail_ammo", "pocket_1", 0, 7}}, feet, 0.0F);
        match.Run(2);
        const K::EntityId held = match.InSlot(player, kPocket1);
        REQUIRE(held != 0);
        REQUIRE(!match.Ask(player, Drop(held)).refused);
        const PW::OnGround* lying = match.World().Get<PW::OnGround>(held);
        REQUIRE(lying != nullptr);
        const float ahead = match.World().Resource<PW::GameRules>()->tables.groundItems.dropDistance;
        CHECK_MESSAGE(sim::OverGround(lying->position, feet) == doctest::Approx(solid ? 0.0F : ahead).epsilon(0.01), "[boss-solid-drop]");
        CHECK_MESSAGE(std::abs(lying->position.y) < 0.01F, "[boss-solid-drop]");
        if (solid) {
            match.Take(player, held);
            CHECK_MESSAGE(match.World().Get<PW::ItemIn>(held) != nullptr, "[boss-solid-drop] taken up again");
        }
        match.UseLooking(player, match.LookAtPoint(player, {5.0F, 0.5F, 5.3F}));
        CHECK_MESSAGE((match.SearchOf(player).holder == PW::SceneEntity(801)) == !solid, "[boss-solid-use]");
    }
}

TEST_CASE("world: solid part: walked against from any side it is not entered and holds nobody fast, till it is gone") {
    const float radius = Kinds().characters.Player().bodySize.radius;
    // How far a body's middle is from the trunk, over the ground.
    const auto apart = [](const Math::Vec3& feet, const float yaw) {
        const Math::Vec3 way = feet - kHome;
        const float x = std::abs(way.x * std::cos(yaw) - way.z * std::sin(yaw)), z = std::abs(way.x * std::sin(yaw) + way.z * std::cos(yaw));
        return std::hypot(std::max(x - kHalfTrunk, 0.0F), std::max(z - kHalfTrunk, 0.0F));
    };
    const auto walk = [](MonsterMatch& match, const K::EntityId id, const float yaw) {
        PW::PlayerInput input{.yaw = yaw, .present = 1};
        input.forward = 1.0F;
        match.Steer(id, input);
    };
    const auto along = [](const float yaw) { return Math::Vec3{std::sin(yaw), 0.0F, std::cos(yaw)}; };
    for (const float yaw : {0.0F, 0.6F}) {
        for (int side = 0; side < 4; ++side) {
            for (const float slant : {-0.25F, 0.0F, 0.25F}) {
                CAPTURE(yaw);
                CAPTURE(side);
                CAPTURE(slant);
                AreaMatch match(Alone("solid", yaw));
                const float out = yaw + 0.5F * kHalfTurn * static_cast<float>(side), way = out + kHalfTurn + slant * kHalfTurn;
                const K::EntityId player = match.AddPlayer(kHome + along(out) * 1.4F);
                const Math::Vec3 from = match.Body(player).feet;
                walk(match, player, way);
                float nearest = 9.0F;
                for (std::uint64_t step = 0; step < Ticks(2.0); ++step) {
                    match.Run(1);
                    nearest = std::min(nearest, apart(match.Body(player).feet, yaw));
                }
                CHECK_MESSAGE(nearest > radius - 0.01F, "[boss-solid-walk] " << nearest);
                REQUIRE_MESSAGE(nearest < radius + 0.05F, "[boss-solid-walk] it was walked against");
                const Math::Vec3 went = match.Body(player).feet - from;
                // Slantwise: along the side and past its corner.
                if (slant != 0.0F) CHECK_MESSAGE(sim::OverGround(match.Body(player).feet, from) > 2.0F, "[boss-solid-slide] " << went.x << " " << went.z);
            }
        }
    }
    // Dead it stands a while, and stops as before; gone, the way is free. Without the part it never stopped anybody.
    for (const bool solid : {true, false}) {
        CAPTURE(solid);
        AreaMatch match(Alone(solid ? "solid" : "open"));
        const K::EntityId player = match.AddPlayer(kHome - Math::Vec3{0.0F, 0.0F, 1.4F});
        *match.World().GetMut<PW::MonsterHealth>(match.monster) = PW::MonsterHealth{.hp = 0, .deathTick = TickOf(match.World())};
        walk(match, player, 0.0F);
        match.Run(static_cast<int>(Ticks(1.5)));
        REQUIRE(match.Out() != 0U);
        CHECK_MESSAGE((match.Body(player).feet.z < kHome.z - kHalfTrunk) == solid, "[boss-solid-dead]");
        match.Run(static_cast<int>(Ticks(1.5)));
        REQUIRE(match.Out() == 0U);
        CHECK_MESSAGE(match.Body(player).feet.z > kHome.z, "[boss-solid-gone]");
    }
}

TEST_CASE("world: solid part: a part that cannot stand in the way is refused, and one that comes again") {
    const auto refused = [](const std::string& character, const std::string& hits, const std::string& why) {
        const ContentFolder folder;
        folder.Kind("solid", character, hits);
        folder.Characters({"player", "solid"});
        folder.Write("spawns/solid.json", R"({"version": 3, "id": "solid", "character": "solid"})");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["solid.json"]})");
        folder.BareArena();
        std::string error;
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[boss-solid-refused] " << why);
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[boss-solid-refused] " << error);
    };
    refused(TrunkText(R"(, "solid_part": "trunk", "movement": {"mode": "walk", "movement_speed": 2, "turn_degrees_per_second": 90})"), kTrunkHits, "with movement");
    refused(TrunkText(R"(, "solid_part": "arm")"), kTrunkHits, "is moved by the attack 'tap'");
    refused(TrunkText(R"(, "solid_part": "tail")"), kTrunkHits, "no part 'tail'");
    refused(TrunkText(R"(, "health_bar": "beside")"), kTrunkHits, "health_bar is not 'overhead' or 'screen'");
    refused(TrunkText(kSolid), HitboxHead() + R"("shapes": [{"part": "trunk", "kind": "box", "offset": [0, 1, 0], "half": [0.75, 1, 0.75]},
        {"part": "trunk", "kind": "box", "offset": [0, 2.5, 0], "half": [0.5, 0.5, 0.5]}, {"part": "arm", "kind": "box", "offset": [1.2, 1.5, 0], "half": [0.2, 0.2, 0.2]}]})",
            "more than one shape");
    // One with a model: the players' files, without their movement.
    std::string model = ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / "characters" / "player" / "character.json");
    const std::size_t movement = model.find("\"movement\"");
    REQUIRE(movement != std::string::npos);
    model.replace(movement, model.find('}', movement) + 1 - movement, R"("remains_seconds": 1, "solid_part": "body")");
    // (Kind writes its names.)
    const std::size_t names = model.find("\"id\""), hitbox = model.find("\"hitbox\"");
    REQUIRE((names != std::string::npos && hitbox != std::string::npos));
    model.erase(names, model.find('\n', hitbox) - names);
    refused(model, kTrunkHits, "with a model");

    std::string error;
    CHECK_FALSE_MESSAGE(Read(Kinds(), Room(Point(701, "solid", kHome, 0.0F, RespawnAfter(2.0))), error).has_value(), "[boss-solid-again]");
    CHECK_MESSAGE(error.find("solid_part") != std::string::npos, "[boss-solid-again] " << error);
    CHECK_MESSAGE(Read(Kinds(), Room(Point(701, "open", kHome, 0.0F, RespawnAfter(2.0))), error).has_value(), "[boss-solid-again] " << error);
}

// The shipped hall. What it is and how long anything takes is read from its files: they are the author's to change.
namespace {
struct HallMatch : PlayedMatch {
    K::EntityId monster = 0;
    PW::MonsterBody stands;
    PW::Area hall;

    static std::size_t Arena() {
        const auto arena = ContentAsShipped()->FindArena("kiriyu_extraction_250m");
        REQUIRE(arena.has_value());
        return *arena;
    }
    HallMatch() : PlayedMatch(ContentAsShipped(), Survival(), Arena()) {
        Run(4);
        for (const K::EntityId id : World().Keys<PW::MonsterBody>()) {
            if (Kind(id).name == "inn_keeper") monster = id;
        }
        REQUIRE(monster != 0);
        stands = *World().Get<PW::MonsterBody>(monster);
        const PW::Area* area = PW::AreaAt(World(), stands.feet);
        REQUIRE(area != nullptr);
        hall = *area;
    }
    const C::CharacterDefinition& Kind(const K::EntityId id) { return PW::KindOf(*World().Resource<PW::GameRules>(), *World().Get<PW::CharacterKindId>(id)); }
    const PW::MonsterAct& Act() { return *World().Get<PW::MonsterAct>(monster); }
    std::uint32_t Whole() { return World().Resource<PW::GameRules>()->characters.Player().stats.maximumHp; }
    // Before it, so far from its middle.
    Math::Vec3 Before(const float metres) const { return stands.feet + Math::Vec3{std::sin(stands.yaw), 0.0F, std::cos(stands.yaw)} * metres; }
    // The farthest before it that is in the hall.
    float ToTheEdge() const {
        float metres = 0.0F;
        while (hall.Holds(Before(metres + 0.1F))) metres += 0.1F;
        return metres;
    }
    // Only this attack may begin (nullopt: none).
    void Allow(const std::optional<std::size_t> attack) {
        std::vector<std::uint64_t>& ready = World().GetMut<PW::MonsterBrain>(monster)->attackReady;
        for (std::size_t i = 0; i < ready.size(); ++i) ready[i] = attack == i ? 0 : ~std::uint64_t{0};
    }
    std::uint64_t Begins(const double within) {
        const std::uint64_t before = Act().since;
        for (std::uint64_t step = 0; step < Ticks(within); ++step) {
            Run(1);
            if (Act().since != before) return Act().since;
        }
        return 0;
    }
    void RunTo(const std::uint64_t tick) {
        while (TickOf(World()) < tick) Run(1);
    }
    // Whether the attack under way covers a place.
    bool Covered(const Math::Vec3& place) {
        const auto landings = Act().Landings();
        return std::any_of(landings.begin(), landings.end(), [&](const Math::Vec3& landing) {
            const auto ground = sim::GroundCovered(Kind(monster).attacks[Act().attack], stands.feet, landing);
            return ground && ground->Holds(place);
        });
    }
    // The nearest to a side of a place that it does not.
    Math::Vec3 Aside(Math::Vec3 place) {
        while (Covered(place)) place = place + Math::Vec3{std::cos(stands.yaw), 0.0F, -std::sin(stands.yaw)} * 0.05F;
        return place;
    }
};
} // namespace

TEST_CASE("world: the shipped hall: who stands still is struck by each attack, and who left its ground is not") {
    HallMatch match;
    const C::CharacterDefinition& kind = match.Kind(match.monster);
    REQUIRE(!kind.attacks.empty());
    match.Allow(std::nullopt);
    const Math::Vec3 stood = match.Before(0.5F * match.ToTheEdge());
    const K::EntityId player = match.AddPlayer(stood, 0.0F, {});
    match.Run(20);
    std::size_t landed = 0;
    for (std::size_t attack = 0; attack < kind.attacks.size(); ++attack) {
        // (Another marks no ground to leave.)
        if (kind.attacks[attack].landings == 0) continue;
        ++landed;
        for (const bool leaves : {false, true}) {
            CAPTURE(kind.attacks[attack].name);
            CAPTURE(leaves);
            match.World().GetMut<PW::PlayerBody>(player)->feet = stood;
            match.World().GetMut<PW::PlayerCombat>(player)->hp = match.Whole();
            match.Allow(attack);
            const std::uint64_t since = match.Begins(8.0);
            REQUIRE_MESSAGE(since != 0U, "[boss-hall-begins]");
            match.Allow(std::nullopt);
            const auto steps = sim::StepsOf(kind.attacks[attack], static_cast<std::uint64_t>(kStep));
            REQUIRE_MESSAGE(match.Covered(stood), "[boss-hall-dodge] it is aimed at who stands there");
            const Math::Vec3 aside = match.Aside(stood);
            match.RunTo(since + steps.strike - 1);
            if (leaves) match.World().GetMut<PW::PlayerBody>(player)->feet = aside;
            match.RunTo(since + steps.strike + 4);
            CHECK_MESSAGE((match.Combat(player).hp < match.Whole()) == !leaves, "[boss-hall-dodge]");
        }
    }
    REQUIRE(landed > 0U);
}

TEST_CASE("world: the shipped hall: an attack that opens a part opens it to a shot as it strikes, and it is worth the shot") {
    HallMatch match;
    const C::CharacterDefinition& kind = match.Kind(match.monster);
    match.Allow(std::nullopt);
    const Math::Vec3 stood = match.Before(0.5F * match.ToTheEdge());
    const K::EntityId player = match.AddPlayer(stood, 0.0F, {});
    match.Run(20);
    std::size_t opens = 0;
    for (std::size_t attack = 0; attack < kind.attacks.size(); ++attack) {
        CAPTURE(kind.attacks[attack].name);
        if (!kind.attacks[attack].exposes) continue;
        ++opens;
        const sim::HitPart weak = kind.attacks[attack].exposes->part;
        match.World().GetMut<PW::PlayerCombat>(player)->hp = match.Whole();
        match.Allow(attack);
        const std::uint64_t since = match.Begins(8.0);
        REQUIRE(since != 0U);
        match.Allow(std::nullopt);
        const std::uint64_t strike = since + sim::StepsOf(kind.attacks[attack], static_cast<std::uint64_t>(kStep)).strike;
        // From where who got out of its way stands.
        const Math::Vec3 eye = match.Aside(stood) + Math::Vec3{0.0F, match.World().Resource<PW::GameRules>()->characters.Player().bodySize.eyeHeight, 0.0F};
        const auto meets = [&](const std::uint64_t tick) {
            const auto moment = PW::MomentOf(match.Act(), *match.World().Get<PW::MonsterHealth>(match.monster), tick, static_cast<std::uint64_t>(kStep));
            const auto parts = PW::PlaceParts(kind, match.stands.feet, match.stands.yaw, moment);
            const auto shown = std::find_if(parts.begin(), parts.end(), [&](const PW::PlacedPart& part) { return part.shape.part == weak; });
            REQUIRE(shown != parts.end());
            const Math::Ray ray{eye, Math::Normalize(shown->shape.a - eye)};
            const auto hit = PW::StrikeStanding(kind, match.stands.feet, match.stands.yaw, moment, ray, 100.0F, std::nullopt);
            REQUIRE(hit.has_value());
            return hit->part;
        };
        CHECK_MESSAGE(meets(strike - 1) != weak, "[boss-hall-weak] covered till it strikes");
        CHECK_MESSAGE(meets(strike) == weak, "[boss-hall-weak]");
        const sim::HitPart covered = meets(strike - 1);
        CHECK_MESSAGE(kind.parts.Find(weak)->permille > kind.parts.Find(covered)->permille, "[boss-hall-weak] worth the shot");
    }
    REQUIRE(opens > 0U);
}

TEST_CASE("world: the shipped hall: outside its door nothing is begun; at the door an attack still reaches") {
    HallMatch match;
    const float edge = match.ToTheEdge();
    const K::EntityId player = match.AddPlayer(match.Before(edge + 1.0F), 0.0F, {});
    match.Run(20);
    REQUIRE(PW::AreaAt(match.World(), match.Body(player).feet) == nullptr);
    CHECK_MESSAGE(match.Begins(10.0) == 0U, "[boss-hall-outside]");
    CHECK_MESSAGE(match.Combat(player).hp == match.Whole(), "[boss-hall-outside]");
    // At its door.
    match.World().GetMut<PW::PlayerBody>(player)->feet = match.Before(edge - 0.1F);
    REQUIRE_MESSAGE(match.Begins(2.0) != 0U, "[boss-hall-door]");
    match.Run(static_cast<int>(Ticks(3.0)));
    CHECK_MESSAGE(match.Combat(player).hp < match.Whole(), "[boss-hall-door]");
    // One of its attacks that covers a lane from it reaches the door as well.
    const C::CharacterDefinition& kind = match.Kind(match.monster);
    const bool reaches = std::any_of(kind.attacks.begin(), kind.attacks.end(), [&](const sim::MeleeAttack& attack) {
        return attack.shape == sim::AttackShape::Box && attack.reachMetres + kind.bodySize.radius >= edge - 0.1F;
    });
    CHECK_MESSAGE(reaches, "[boss-hall-door] a lane");
}

TEST_CASE("world: shipped scenes: a monster that does not walk stands clear of the walls") {
    // The editor draws every monster as one box, as large as those that walk need (DescriptionTests.cpp's box of a monster
    // point), so it does not tell that a larger one is stuck in a wall. This does, of every one that does not walk.
    namespace P = GYO::Engine::Physics3d;
    namespace T = GYO::Engine::Transform;
    const auto content = ContentAsShipped();
    std::size_t stood = 0;
    for (std::size_t arena = 0; arena < content->arenas.size(); ++arena) {
        const auto& objects = content->scenes.at(arena).objects;
        if (std::none_of(objects.begin(), objects.end(), [](const PW::SceneObject& object) { return object.kind == PW::kMonstersKind; })) continue;
        PlayedMatch match(content, Survival(), arena);
        match.Run(4);
        K::World& world = match.World();
        for (const K::EntityId id : world.Keys<PW::MonsterBody>()) {
            const C::CharacterDefinition& kind = PW::KindOf(*world.Resource<PW::GameRules>(), *world.Get<PW::CharacterKindId>(id));
            if (kind.movementAbility) continue;
            CAPTURE(arena);
            CAPTURE(kind.name);
            ++stood;
            // What stops others, else its body.
            const PW::MonsterBody& body = *world.Get<PW::MonsterBody>(id);
            P::Pose at{body.feet + Math::Vec3{0.0F, 0.5F * kind.bodySize.height, 0.0F}, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, body.yaw)};
            Math::Vec3 half{kind.bodySize.radius, 0.5F * kind.bodySize.height, kind.bodySize.radius};
            if (const P::Collider* solid = world.Get<P::Collider>(id)) {
                at = P::Pose{world.Get<T::Transform>(id)->translation, world.Get<T::Transform>(id)->rotation};
                half = std::get<P::Cuboid>(solid->shape).halfExtents;
            }
            // Upright capsules side by side, a centimetre in from its sides (what it stands on touches it). They leave no gap
            // inside; at its sides they leave grooves some 5 cm deep, at its edges 9 cm, under and over it 13 cm: what is
            // narrower than a post and in it by less than that is not told of.
            constexpr float kRadius = 0.18F, kApart = 0.25F, kClear = 0.01F;
            REQUIRE(std::min({half.x, half.y, half.z}) > kRadius + kClear);
            const auto places = [&](const float reach) {
                const float most = reach - kRadius - kClear;
                const int gaps = static_cast<int>(std::ceil(2.0F * most / kApart));
                std::vector<float> all;
                for (int i = 0; i <= gaps; ++i) all.push_back(-most + 2.0F * most * static_cast<float>(i) / static_cast<float>(gaps));
                return all;
            };
            const float up = half.y - kRadius - kClear;
            std::size_t walls = 0;
            for (const K::EntityId other : world.Keys<P::Collider>()) {
                if (other == id || world.Get<PW::Sensor>(other) != nullptr || world.Get<K::ChildOf>(other) != nullptr) continue;
                const T::Transform& stands = *world.Get<T::Transform>(other);
                ++walls;
                std::size_t within = 0;
                for (const float x : places(half.x)) {
                    for (const float z : places(half.z)) {
                        const P::Shape post{P::Capsule{Math::Vec3{x, -up, z}, Math::Vec3{x, up, z}, kRadius}};
                        const auto contact = P::FindContact(post, at, world.Get<P::Collider>(other)->shape,
                                                            P::Pose{stands.translation, stands.rotation}, 0.0F);
                        REQUIRE(contact.has_value());
                        if (contact->has_value()) ++within;
                    }
                }
                CHECK_MESSAGE(within == 0U, "[boss-solid-clear] collider " << other << " is in it at " << within << " places");
            }
            REQUIRE(walls > 0U);
        }
    }
    REQUIRE(stood > 0U);
}
