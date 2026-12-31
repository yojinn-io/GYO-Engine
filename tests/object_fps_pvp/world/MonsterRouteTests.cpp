// How a monster finds its way (world/MonsterRoute.hpp; monster-path declaration 7.2: P6 to P17), from outside: where it
// comes to and when it looks for a way. On the shipped training arena with the shipped monster, and between boxes of the
// tests' own on a surface drawn over them.
#include <doctest/doctest.h>

#include "MonsterTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/MonsterCrowd.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include "engine/authority/Consistency.hpp"
#include "engine/base/Error.hpp"
#include "engine/navigation/NavMesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace Nav = GYO::Engine::Navigation;

// ---- On the shipped training arena: its block stands from (9, 9) to (11, 11), 2 m high.

struct ShippedMatch : MonsterMatch {
    explicit ShippedMatch(const Math::Vec3& from) : MonsterMatch(ContentAsShipped(), 0, 0, from) {}
    const Math::Vec3& Feet(const K::EntityId monster) { return World().Get<PW::MonsterBody>(monster)->feet; }
    void Put(const Math::Vec3& feet) { World().GetMut<PW::PlayerBody>(shooter)->feet = feet; }
    void Tell(const K::EntityId monster, const Math::Vec3& place) {
        World().GetMut<PW::MonsterBrain>(monster)->lastKnown = place;
        World().GetMut<PW::MonsterBrain>(monster)->heard = true;
    }
    // The player shot it from place just now, and it is certain of him: it goes there at once, and hunts him as soon as it sees him.
    void Rouse(const K::EntityId monster, const Math::Vec3& place) {
        const std::uint64_t now = TickOf(World());
        PW::MonsterBrain& mind = *World().GetMut<PW::MonsterBrain>(monster);
        mind.lastKnown = place;
        mind.hurt = true;
        mind.notices = {{shooter, {.share = 1.0F, .certain = true, .seenTick = now, .struckTick = now}}};
    }
    // The longest it goes without coming forward until it is at place, or for so long.
    std::uint64_t LongestHeld(const K::EntityId monster, const Math::Vec3& place, const double seconds) {
        std::uint64_t longest = 0;
        for (std::uint64_t step = 0; step < Ticks(seconds) && OverGround(Feet(monster), place) > sim::kArriveMetres; ++step) {
            Run(1);
            longest = std::max(longest, TickOf(World()) - World().Get<PW::MonsterFooting>(monster)->progressTick);
        }
        return longest;
    }
};
// Out of its sight and hearing wherever it goes in these tests.
constexpr Math::Vec3 kFarCorner{19.5F, 0.0F, 0.5F};

// ---- Between the tests' own boxes

// Thinks so seldom that it does what the test says (Send).
const std::string kPuppetBrain = R"({"version": 3, "id": "puppet", "think_seconds": 1000, "sight": {"zones": [{"degrees": 1, "from_metres": 0, "to_metres": 0.1}]}, "hearing": 0, "states": [
    {"name": "go", "do": {"action": "go", "to": "last_known"}}]})";

const PW::GameContent& Walkers() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        folder.Kind("walker", CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1},
            "movement": {"mode": "walk", "movement_speed": 2.5, "step_height": 0.5, "turn_degrees_per_second": 720},
            "attacks": [{"name": "slam", "damage": 25, "reach_metres": 1, "arc_degrees": 60, "windup_seconds": 0.8, "recovery_seconds": 0.6, "cooldown_seconds": 2}],
            "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}]}, "remains_seconds": 5, "blocks": {"body": [1, 1, 1]},
            "moods": ["calm", "wary", "search", "hunt"]})",
                    R"({"version": 2, "shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]}]})");
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "walker"]})");
        folder.Write("brains/puppet.json", kPuppetBrain);
        folder.Write("brains/brains.json", R"({"version": 1, "brains": ["stalker.json", "puppet.json"]})");
        folder.Write("spawns/stalker.json", R"({"version": 3, "id": "stalker", "character": "walker", "brain": "stalker"})");
        folder.Write("spawns/puppet.json", R"({"version": 3, "id": "puppet", "character": "walker", "brain": "puppet"})");
        folder.Write("spawns/post.json", R"({"version": 3, "id": "post", "character": "walker"})");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["stalker.json", "puppet.json", "post.json"]})");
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

// The surface over the ground (20 m x 20 m) and the tops of the boxes for the walker, in squares of 0.25 m: what is half
// a metre from every box that stands or hangs in its way. Two heights are never joined: there are no steps.
Nav::NavMesh DrawnOver(const std::vector<Math::Aabb>& boxes) {
    constexpr float kRadius = 0.5F, kRoom = 2.0625F, kCell = 0.25F;
    Nav::NavMeshDocument index;
    index.body = {"walker", kRadius, kRoom, 0.5F};
    index.horizontalUnit = kCell;
    index.verticalUnit = kCell;
    index.tiles.push_back({});
    Nav::NavTileDocument tile;
    std::map<std::vector<std::int32_t>, std::uint32_t> known;
    const auto draw = [&](const float height, const Math::Aabb& within) {
        const auto cell = [](const float at) { return static_cast<std::int32_t>(std::lround(at / kCell)); };
        for (std::int32_t x = cell(within.minimum.x + kRadius); x < cell(within.maximum.x - kRadius); ++x) {
            for (std::int32_t z = cell(within.minimum.z + kRadius); z < cell(within.maximum.z - kRadius); ++z) {
                const float middleX = (static_cast<float>(x) + 0.5F) * kCell, middleZ = (static_cast<float>(z) + 0.5F) * kCell;
                const bool blocked = std::ranges::any_of(boxes, [&](const Math::Aabb& box) {
                    return box.maximum.y > height && box.minimum.y < height + kRoom && middleX > box.minimum.x - kRadius && middleX < box.maximum.x + kRadius &&
                           middleZ > box.minimum.z - kRadius && middleZ < box.maximum.z + kRadius;
                });
                if (blocked) continue;
                Nav::NavPolygon polygon;
                for (const auto& [cornerX, cornerZ] : {std::pair{x, z}, {x + 1, z}, {x + 1, z + 1}, {x, z + 1}}) {
                    const auto found = known.try_emplace({cornerX, cell(height), cornerZ}, static_cast<std::uint32_t>(tile.vertices.size()));
                    if (found.second) tile.vertices.push_back({cornerX, cell(height), cornerZ});
                    polygon.push_back(found.first->second);
                }
                tile.polygonFloors.push_back({static_cast<std::uint32_t>(tile.floors.size())});
                tile.floors.push_back(polygon);
                tile.polygons.push_back(polygon);
            }
        }
    };
    draw(0.0F, {{0.0F, 0.0F, 0.0F}, {20.0F, 0.0F, 20.0F}});
    for (const Math::Aabb& box : boxes) draw(box.maximum.y, box);
    const Nav::NavTileDocument* const tiles[] = {&tile};
    auto mesh = Nav::NavMesh::Build(index, tiles);
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? std::string() : GYO::Engine::Base::Describe(mesh.error())));
    return std::move(*mesh);
}

struct RouteMatch : MindMatch {
    // drawn: what the surface knows of, when that is not what stands there.
    RouteMatch(const std::string& objects, const std::vector<Math::Aabb>& boxes, const std::vector<Math::Aabb>& drawn, const Math::Vec3& from = kAway,
               const sim::ArenaNav& limits = {})
        : MindMatch(Furnished(Walkers(), objects), boxes, from) {
        World().ResourceMut<PW::WalkableGround>()->surfaces.push_back(DrawnOver(drawn));
        World().ResourceMut<PW::GameRules>()->arena.nav = limits;
    }
    RouteMatch(const std::string& objects, const std::vector<Math::Aabb>& boxes) : RouteMatch(objects, boxes, boxes) {}
    void Send(const K::EntityId monster, const Math::Vec3& place) {
        *World().GetMut<PW::MonsterIntent>(monster) = PW::MonsterIntent{.aim = PW::MonsterAim::Go, .place = place};
    }
    const PW::MonsterRoute& Route(const K::EntityId monster) { return *World().Get<PW::MonsterRoute>(monster); }
    bool Arrived(const K::EntityId monster) {
        return PW::HasArrived(Route(monster), Stood(monster).feet, 1.5F, World().Get<PW::MonsterIntent>(monster)->place);
    }
    // How often it found a way while it ran for so long.
    int Searches(const K::EntityId monster, const double seconds) {
        int searches = 0;
        for (std::uint64_t step = 0; step < Ticks(seconds); ++step) {
            const std::uint64_t before = Route(monster).foundTick;
            Run(1);
            if (Route(monster).foundTick != before) ++searches;
        }
        return searches;
    }
};
std::string Puppet(const int id, const Math::Vec3& at) { return Point(id, "puppet", at, 0.0F); }
sim::ArenaNav Limits(const std::uint32_t search, const std::uint32_t step) {
    sim::ArenaNav limits;
    limits.searchPolygons = search;
    limits.stepPolygons = step;
    return limits;
}

const std::vector<Math::Aabb> kNothing{};
// Between kHome and what is behind it.
const Math::Aabb kBlock{{3.0F, 0.0F, 8.0F}, {7.0F, 2.0F, 12.0F}};
constexpr Math::Vec3 kBehind{5.0F, 0.0F, 14.0F};

} // namespace

TEST_CASE("world: ways: on the training arena it goes round the block to a shot fired behind it") {
    const Math::Vec3 behind{10.0F, 0.0F, 8.0F};
    ShippedMatch match(behind);
    const K::EntityId monster = match.Out();
    match.Fire({10.0F, 5.0F, 0.0F});
    match.Release(match.shooter);
    match.Put(kFarCorner);
    const std::uint64_t held = match.LongestHeld(monster, behind, 16.0);
    CHECK_MESSAGE(OverGround(match.Feet(monster), behind) <= sim::kArriveMetres, "[mp-shipped-block] it is there");
    CHECK_MESSAGE(held < Ticks(1.0), "[mp-shipped-block] held for " << held);
}

TEST_CASE("world: ways: whoever runs round the block has it after him, and is struck where he stops") {
    // On the other side of the block from it, out of its sight: straight at him is into the block.
    const auto at = [](const float angle) { return Math::Vec3{10.0F - 2.0F * std::sin(angle), 0.0F, 10.0F - 2.0F * std::cos(angle)}; };
    ShippedMatch match(at(0.0F));
    const K::EntityId monster = match.Out();
    match.World().GetMut<PW::MonsterBody>(monster)->feet = {10.0F, 0.0F, 12.0F};
    const auto ready = match.World().Get<PW::MonsterBrain>(monster)->attackReady;
    for (std::uint64_t& tick : match.World().GetMut<PW::MonsterBrain>(monster)->attackReady) tick = ~std::uint64_t{0};
    match.Rouse(monster, at(0.0F));
    // Once round at 2 m/s, 2 m from its middle.
    const int steps = static_cast<int>(Ticks(2.0 * kHalfTurn));
    std::uint64_t held = 0;
    float farthest = 0.0F;
    for (int step = 0; step <= steps; ++step) {
        const Math::Vec3 prey = at(2.0F * kHalfTurn * static_cast<float>(step) / static_cast<float>(steps));
        match.Put(prey);
        match.Run(1);
        farthest = std::max(farthest, OverGround(match.Feet(monster), prey));
        held = std::max(held, TickOf(match.World()) - match.World().Get<PW::MonsterFooting>(monster)->progressTick);
    }
    CHECK_MESSAGE(held < Ticks(0.25), "[mp-shipped-chase] held for " << held);
    // It goes to where he is, not first to where he was: 4 m from him at the start, and never more.
    CHECK_MESSAGE(farthest < 4.2F, "[mp-shipped-chase] the farthest from him: " << farthest);
    match.Run(static_cast<int>(Ticks(2.0)));
    CHECK_MESSAGE(OverGround(match.Feet(monster), at(0.0F)) < 1.5F, "[mp-shipped-chase] at him: " << OverGround(match.Feet(monster), at(0.0F)));
    match.World().GetMut<PW::MonsterBrain>(monster)->attackReady = ready;
    match.Run(static_cast<int>(Ticks(3.0)));
    CHECK_MESSAGE(match.Combat(match.shooter).hp < 100'000U, "[mp-shipped-chase] struck");
}

TEST_CASE("world: ways: it goes round a door, shut or open") {
    for (const std::uint8_t open : {std::uint8_t{0}, std::uint8_t{1}}) {
        CAPTURE(open);
        ShippedMatch match(kFarCorner);
        const K::EntityId monster = match.Out();
        SetOnOff(match.World(), PW::SceneEntity(1), open);
        match.World().GetMut<PW::MonsterBody>(monster)->feet = {14.5F, 0.0F, 6.0F};
        match.Put({0.5F, 0.0F, 19.5F});
        const Math::Vec3 through{14.5F, 0.0F, 2.0F};
        match.Tell(monster, through);
        std::uint64_t held = 0;
        bool inFrame = false;
        for (std::uint64_t step = 0; step < Ticks(14.0) && OverGround(match.Feet(monster), through) > sim::kArriveMetres; ++step) {
            held = std::max(held, match.LongestHeld(monster, through, 1.0 / 64.0));
            const Math::Vec3& feet = match.Feet(monster);
            inFrame = inFrame || (std::abs(feet.z - 4.0F) < 0.1F && feet.x > 13.5F && feet.x < 15.5F);
        }
        CHECK_MESSAGE(OverGround(match.Feet(monster), through) <= sim::kArriveMetres, "[mp-shipped-door] it is there");
        CHECK_MESSAGE(!inFrame, "[mp-shipped-door] beside it, not through it");
        CHECK_MESSAGE(held < Ticks(0.25), "[mp-shipped-door] held for " << held);
    }
}

TEST_CASE("world: ways: below a place it cannot get up to it stands as near as it can, turned to it, and looks for no other way") {
    const Math::Aabb ledge{{8.0F, 0.0F, 8.0F}, {12.0F, 1.5F, 12.0F}};
    RouteMatch match(Point(701, "stalker", kHome, 0.0F), {ledge});
    const K::EntityId monster = match.Out();
    match.Disarm(monster);
    match.Put(match.shooter, {9.2F, 1.5F, 10.0F});
    match.Run(static_cast<int>(Ticks(8.0)));
    REQUIRE_MESSAGE(match.Mind(monster).seesTarget, "it sees him up there");
    REQUIRE(match.Doing(monster) == "chase");
    CHECK_MESSAGE(match.Route(monster).kind == PW::RouteKind::Nearest, "[mp-below-seen]");
    const PW::MonsterBody stood = match.Stood(monster);
    CHECK_MESSAGE(OverGround(stood.feet, {9.2F, 0.0F, 10.0F}) < 1.85F, "[mp-below-seen] beside the ledge");
    CHECK_MESSAGE(std::abs(stood.yaw - std::atan2(9.2F - stood.feet.x, 10.0F - stood.feet.z)) < 0.05F, "[mp-below-seen] turned to him");
    float moved = 0.0F;
    int searches = 0;
    for (std::uint64_t step = 0; step < Ticks(5.0); ++step) {
        searches += match.Searches(monster, 1.0 / 64.0);
        moved = std::max(moved, OverGround(match.Stood(monster).feet, stood.feet));
    }
    CHECK_MESSAGE(moved < 0.05F, "[mp-below-seen] it stands: " << moved);
    CHECK_MESSAGE(searches == 0, "[mp-below-seen]");
    // He goes along the edge: a little, then on.
    match.Put(match.shooter, {9.2F, 1.5F, 10.4F});
    CHECK_MESSAGE(match.Searches(monster, 1.0) == 0, "[mp-below-moves] nothing for a little");
    match.Put(match.shooter, {9.2F, 1.5F, 10.7F});
    // The whole floor is more than one search looks at: once more at the end.
    const int along = match.Searches(monster, 1.0);
    CHECK_MESSAGE((along >= 1 && along <= 2), "[mp-below-moves] " << along);
    CHECK_MESSAGE(match.Stood(monster).feet.z > stood.feet.z + 0.4F, "[mp-below-moves] it goes along: " << match.Stood(monster).feet.z);
}

TEST_CASE("world: ways: two below a place they cannot get up to stand beside one another, turned to it, and look for no other way") {
    const Math::Aabb ledge{{8.0F, 0.0F, 8.0F}, {12.0F, 1.5F, 12.0F}};
    RouteMatch match(Point(701, "stalker", kHome, 0.0F) + ", " + Point(702, "stalker", {6.5F, 0.0F, 4.0F}, 0.0F), {ledge});
    const std::vector<K::EntityId> monsters{match.Out(701), match.Out(702)};
    for (const K::EntityId monster : monsters) match.Disarm(monster);
    match.Put(match.shooter, {9.2F, 1.5F, 10.0F});
    match.Run(static_cast<int>(Ticks(9.0)));
    for (const K::EntityId monster : monsters) {
        const PW::MonsterBody before = match.Stood(monster);
        REQUIRE(match.Doing(monster) == "chase");
        CHECK_MESSAGE(match.Route(monster).kind == PW::RouteKind::Nearest, "[mp-below-two]");
        CHECK_MESSAGE(match.Searches(monster, 4.0) == 0, "[mp-below-two]");
        CHECK_MESSAGE(OverGround(match.Stood(monster).feet, before.feet) < 0.05F, "[mp-below-two] it stands");
        CHECK_MESSAGE(std::abs(before.yaw - std::atan2(9.2F - before.feet.x, 10.0F - before.feet.z)) < 0.05F, "[mp-below-two] turned to him");
    }
    CHECK_MESSAGE(OverGround(match.Stood(monsters[0]).feet, match.Stood(monsters[1]).feet) > 0.95F, "[mp-below-two] beside one another");
}

TEST_CASE("world: ways: two sent to one place are both there, one beside the other") {
    RouteMatch match(Puppet(701, kHome) + ", " + Puppet(702, {8.0F, 0.0F, 4.0F}), kNothing);
    const std::vector<K::EntityId> monsters{match.Out(701), match.Out(702)};
    for (const K::EntityId monster : monsters) match.Send(monster, {6.5F, 0.0F, 10.0F});
    match.Run(static_cast<int>(Ticks(5.0)));
    for (const K::EntityId monster : monsters) CHECK_MESSAGE(match.Arrived(monster), "[mp-crowd-there]");
    CHECK_MESSAGE(OverGround(match.Stood(monsters[0]).feet, match.Stood(monsters[1]).feet) > 0.95F, "[mp-crowd-there]");
}

TEST_CASE("world: ways: many at one place, one that can be reached or not, stand round it and are still") {
    const Math::Aabb ledge{{8.0F, 0.0F, 8.0F}, {12.0F, 1.5F, 12.0F}};
    for (const Math::Vec3& place : {Math::Vec3{5.0F, 0.0F, 10.0F}, Math::Vec3{9.2F, 1.5F, 10.0F}}) {
        CAPTURE(place.y);
        std::string points;
        for (int i = 0; i < 9; ++i) points += (i == 0 ? "" : ", ") + Puppet(701 + i, {2.5F + 1.2F * static_cast<float>(i % 3), 0.0F, 2.5F + 1.2F * static_cast<float>(i / 3)});
        RouteMatch match(points, {ledge});
        std::vector<K::EntityId> monsters;
        for (std::uint32_t i = 0; i < 9; ++i) monsters.push_back(match.Out(701 + i));
        for (const K::EntityId monster : monsters) match.Send(monster, place);
        match.Run(static_cast<int>(Ticks(10.0)));
        std::vector<Math::Vec3> stood;
        std::vector<std::uint64_t> found;
        for (const K::EntityId monster : monsters) {
            stood.push_back(match.Stood(monster).feet);
            found.push_back(match.Route(monster).foundTick);
        }
        match.Run(static_cast<int>(Ticks(3.0)));
        for (std::size_t i = 0; i < monsters.size(); ++i) {
            CAPTURE(i);
            CHECK_MESSAGE((match.Route(monsters[i]).ended || match.Arrived(monsters[i])), "[mp-crowd-many] there");
            CHECK_MESSAGE(OverGround(match.Stood(monsters[i]).feet, stood[i]) < 0.02F, "[mp-crowd-many] still");
            CHECK_MESSAGE(match.Route(monsters[i]).foundTick == found[i], "[mp-crowd-many] and looks for no other way");
            CHECK_MESSAGE(OverGround(stood[i], match.Route(monsters[i]).corners.back()) < 4.5F, "[mp-crowd-many] round it, not in a row of 8 m: " << OverGround(stood[i], match.Route(monsters[i]).corners.back()));
            for (std::size_t j = 0; j < i; ++j) CHECK_MESSAGE(OverGround(stood[i], stood[j]) > 0.9F, "[mp-crowd-many] side by side");
        }
    }
}

TEST_CASE("world: ways: in a passage one does not go through who stands there, and is not where he is") {
    // 1.5 m wide, the bodies 1 m: beside him there is no room.
    const std::vector<Math::Aabb> walls{{{3.0F, 0.0F, 6.0F}, {4.25F, 2.0F, 12.0F}}, {{5.75F, 0.0F, 6.0F}, {7.0F, 2.0F, 12.0F}}, {{0.0F, 0.0F, 6.0F}, {3.0F, 2.0F, 12.0F}}, {{7.0F, 0.0F, 6.0F}, {20.0F, 2.0F, 12.0F}}};
    for (const float aside : {0.0F, 0.01F, 0.2F}) {
        CAPTURE(aside);
        RouteMatch match(Puppet(701, {5.0F, 0.0F, 9.0F}) + ", " + Puppet(702, {5.0F + aside, 0.0F, 4.0F}), walls);
        const K::EntityId stands = match.Out(701), comes = match.Out(702);
        match.Send(stands, {5.0F, 0.0F, 9.0F});
        match.Send(comes, {5.0F, 0.0F, 14.0F});
        float nearest = 10.0F;
        for (std::uint64_t step = 0; step < Ticks(12.0); ++step) {
            match.Run(1);
            nearest = std::min(nearest, OverGround(match.Stood(stands).feet, match.Stood(comes).feet));
        }
        CHECK_MESSAGE(nearest > 0.9F, "[mp-crowd-passage] " << nearest);
        CHECK_MESSAGE(match.Stood(comes).feet.z < match.Stood(stands).feet.z, "[mp-crowd-passage] behind him");
        CHECK_MESSAGE(!match.Arrived(comes), "[mp-crowd-passage] it goes elsewhere");
        CHECK_MESSAGE(OverGround(match.Stood(stands).feet, {5.0F, 0.0F, 9.0F}) < 0.05F, "[mp-crowd-passage] he stands");
        // Put into him, near his middle: it comes out where it came from, and he is not moved.
        match.World().GetMut<PW::MonsterBody>(comes)->feet = {5.0F + aside, 0.0F, 8.9F};
        float moved = 0.0F;
        for (std::uint64_t step = 0; step < Ticks(3.0); ++step) {
            match.Run(1);
            moved = std::max(moved, OverGround(match.Stood(stands).feet, {5.0F, 0.0F, 9.0F}));
        }
        CHECK_MESSAGE(match.Stood(comes).feet.z < 8.1F, "[mp-crowd-passage] out of him again: " << match.Stood(comes).feet.z);
        CHECK_MESSAGE(moved < 0.05F, "[mp-crowd-passage] he is not moved: " << moved);
        // He is gone: on it goes.
        match.World().GetMut<PW::MonsterHealth>(stands)->hp = 0;
        match.World().GetMut<PW::MonsterHealth>(stands)->deathTick = TickOf(match.World());
        match.Run(static_cast<int>(Ticks(4.0)));
        CHECK_MESSAGE(match.Arrived(comes), "[mp-crowd-passage] and past");
    }
}

TEST_CASE("world: ways: when who stands before it goes or dies, the next comes up; and it looks to where it goes") {
    // A passage with one end: they stand in it one behind the other.
    const std::vector<Math::Aabb> walls{{{0.0F, 0.0F, 6.0F}, {4.25F, 2.0F, 13.0F}}, {{5.75F, 0.0F, 6.0F}, {20.0F, 2.0F, 13.0F}}, {{4.25F, 0.0F, 12.0F}, {5.75F, 2.0F, 13.0F}}};
    const Math::Vec3 place{5.0F, 0.0F, 11.0F};
    RouteMatch match(Puppet(701, {5.0F, 0.0F, 5.0F}) + ", " + Puppet(702, {5.0F, 0.0F, 3.8F}) + ", " + Puppet(703, {5.0F, 0.0F, 2.6F}), walls);
    const std::vector<K::EntityId> monsters{match.Out(701), match.Out(702), match.Out(703)};
    for (const K::EntityId monster : monsters) match.Send(monster, place);
    match.Run(static_cast<int>(Ticks(7.0)));
    const auto away = [&](const std::size_t i) { return OverGround(match.Stood(monsters[i]).feet, place); };
    CHECK_MESSAGE((away(0) < 0.3F && away(1) > 0.9F && away(2) > 1.9F), "[mp-crowd-next] " << away(0) << " " << away(1) << " " << away(2));
    for (const K::EntityId monster : monsters) CHECK_MESSAGE(match.Arrived(monster), "[mp-crowd-next]");
    match.World().GetMut<PW::MonsterBody>(monsters[2])->yaw = 2.0F;
    match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(std::abs(match.Stood(monsters[2]).yaw) < 0.1F, "[mp-crowd-next] it looks there: " << match.Stood(monsters[2]).yaw);
    // The first dies; the second is sent away.
    match.World().GetMut<PW::MonsterHealth>(monsters[0])->hp = 0;
    match.World().GetMut<PW::MonsterHealth>(monsters[0])->deathTick = TickOf(match.World());
    match.Run(static_cast<int>(Ticks(3.0)));
    CHECK_MESSAGE((away(1) < 0.3F && away(2) > 0.9F && away(2) < 1.3F), "[mp-crowd-next] one up: " << away(1) << " " << away(2));
    match.World().GetMut<PW::MonsterBody>(monsters[1])->feet = {15.0F, 0.0F, 3.0F};
    match.Send(monsters[1], {15.0F, 0.0F, 3.0F});
    match.Run(static_cast<int>(Ticks(3.0)));
    CHECK_MESSAGE(away(2) < 0.3F, "[mp-crowd-next] the last: " << away(2));
}

TEST_CASE("world: ways: who comes after another does not push him into whom he stands before") {
    RouteMatch match(Point(701, "stalker", kHome, 0.0F) + ", " + Point(702, "stalker", {5.2F, 0.0F, 2.5F}, 0.0F), kNothing);
    const std::vector<K::EntityId> monsters{match.Out(701), match.Out(702)};
    for (const K::EntityId monster : monsters) match.Disarm(monster);
    const Math::Vec3 prey{5.0F, 0.0F, 9.0F};
    match.Put(match.shooter, prey);
    float nearest = 10.0F;
    for (std::uint64_t step = 0; step < Ticks(10.0); ++step) {
        match.Run(1);
        for (const K::EntityId monster : monsters) nearest = std::min(nearest, OverGround(match.Stood(monster).feet, prey));
    }
    CHECK_MESSAGE(nearest > 0.75F + 0.2F, "[mp-crowd-prey] " << nearest);
    // One that is on its way comes to be partly in the one before. (Two that stand would share it.)
    const auto away = [&](const K::EntityId monster) { return OverGround(match.Stood(monster).feet, prey); };
    const bool firstBefore = away(monsters[0]) < away(monsters[1]);
    const K::EntityId before = monsters[firstBefore ? 0 : 1], behind = monsters[firstBefore ? 1 : 0];
    const Math::Vec3 stood = match.Stood(before).feet;
    const auto putBehind = [&](const float metres) {
        const float back = 1.0F + metres / OverGround(stood, prey);
        match.World().GetMut<PW::MonsterBody>(behind)->feet = {prey.x + (stood.x - prey.x) * back, 0.0F, prey.z + (stood.z - prey.z) * back};
    };
    putBehind(3.0F);
    match.Run(static_cast<int>(Ticks(0.25)));
    REQUIRE(match.World().Get<PW::MonsterIntent>(behind)->aim == PW::MonsterAim::Go);
    putBehind(0.4F);
    match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(OverGround(match.Stood(before).feet, stood) < 0.02F, "[mp-crowd-prey] the one before is not moved: " << OverGround(match.Stood(before).feet, stood));
    CHECK_MESSAGE(OverGround(match.Stood(before).feet, match.Stood(behind).feet) > 0.95F, "[mp-crowd-prey] the one behind goes back");
}

TEST_CASE("world: ways: a shot from a place it cannot get up to: it goes near, gives up after a second, looks round and goes home") {
    const Math::Aabb ledge{{8.0F, 0.0F, 8.0F}, {12.0F, 2.0F, 12.0F}};
    RouteMatch match(Point(701, "stalker", kHome, kHalfTurn), {ledge}, {ledge}, {10.0F, 2.0F, 10.0F});
    const K::EntityId monster = match.Out();
    match.Shoot({10.0F, 9.0F, 11.0F});
    match.Put(match.shooter, kAway);
    CHECK_MESSAGE(match.Deeds(monster, 3, 2.5) == (std::vector<std::string>{"calm", "stare", "check"}), "[mp-below-heard]");
    std::uint64_t came = 0;
    for (std::uint64_t step = 0; step < Ticks(12.0) && match.Doing(monster) == "check"; ++step) {
        const Math::Vec3 before = match.Stood(monster).feet;
        match.Run(1);
        if (OverGround(before, match.Stood(monster).feet) > 0.01F) came = TickOf(match.World());
    }
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, {10.0F, 0.0F, 10.0F}) < 2.9F, "[mp-below-heard] at the ledge");
    const std::uint64_t stood = TickOf(match.World()) - came;
    // (At half its pace its legs count as come forward every third step: its second may begin two before it last moved.)
    CHECK_MESSAGE((stood >= Ticks(1.0) - 2U && stood <= Ticks(1.3)), "[mp-below-heard] a second: " << stood);
    CHECK_MESSAGE(match.Deeds(monster, 4, 12.0) == (std::vector<std::string>{"peer", "walk_off", "look_back", "calm"}), "[mp-below-heard]");
    match.Run(static_cast<int>(Ticks(5.0)));
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, kHome) <= sim::kArriveMetres, "[mp-below-heard] home");
}

TEST_CASE("world: ways: under a place it is not there, with a surface or without") {
    // A floor over the ground, and no way up.
    const Math::Aabb upper{{2.0F, 3.0F, 8.0F}, {8.0F, 3.25F, 14.0F}};
    for (const bool surface : {true, false}) {
        CAPTURE(surface);
        RouteMatch match(Puppet(701, kHome), {upper});
        if (!surface) match.World().ResourceMut<PW::WalkableGround>()->surfaces.clear();
        const K::EntityId monster = match.Out();
        match.Send(monster, {5.0F, 3.25F, 11.0F});
        match.Run(static_cast<int>(Ticks(6.0)));
        CHECK_MESSAGE(OverGround(match.Stood(monster).feet, {5.0F, 0.0F, 11.0F}) < 0.6F, "[mp-floors] it is under it");
        CHECK_MESSAGE(!match.Arrived(monster), "[mp-floors] and not there");
        match.Send(monster, {5.0F, 0.0F, 11.0F});
        match.Run(static_cast<int>(Ticks(2.0)));
        CHECK_MESSAGE(match.Arrived(monster), "[mp-floors] on its own floor it is");
    }
}

TEST_CASE("world: ways: a place off the surface: at a wall it is there; on a post it goes beside; high in the air it stays") {
    const Math::Aabb wall{{0.0F, 0.0F, 10.0F}, {4.0F, 2.0F, 12.0F}}, post{{11.75F, 0.0F, 3.75F}, {12.25F, 2.0F, 4.25F}};
    RouteMatch match(Puppet(701, kHome), {wall, post});
    const K::EntityId monster = match.Out();
    // In the corner of a wall and the arena's edge, where a player fits and it does not.
    const Math::Vec3 corner{0.25F, 0.0F, 9.75F};
    match.Send(monster, corner);
    match.Run(static_cast<int>(Ticks(6.0)));
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, corner) > sim::kArriveMetres, "[mp-off-wall] it cannot stand nearer");
    CHECK_MESSAGE(match.Route(monster).kind == PW::RouteKind::Reaches, "[mp-off-wall]");
    CHECK_MESSAGE(match.Arrived(monster), "[mp-off-wall]");
    // As high as a jump goes it is the place still, and one over a jump is no other place.
    match.Send(monster, {5.0F, 0.6F, 5.0F});
    CHECK_MESSAGE(match.Searches(monster, 0.1) == 1, "[mp-off-jump]");
    CHECK_MESSAGE(match.Route(monster).kind == PW::RouteKind::Reaches, "[mp-off-jump]");
    match.Send(monster, {5.0F, 0.0F, 5.0F});
    CHECK_MESSAGE(match.Searches(monster, 0.1) == 0, "[mp-off-jump]");
    match.Send(monster, {12.0F, 2.0F, 4.0F});
    match.Run(static_cast<int>(Ticks(6.0)));
    CHECK_MESSAGE(match.Route(monster).kind == PW::RouteKind::Nearest, "[mp-off-post]");
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, {12.0F, 0.0F, 4.0F}) < 1.1F, "[mp-off-post] beside it");
    CHECK_MESSAGE(!match.Arrived(monster), "[mp-off-post]");
    const Math::Vec3 stood = match.Stood(monster).feet;
    match.Send(monster, {5.0F, 9.0F, 5.0F});
    CHECK_MESSAGE(match.Searches(monster, 3.0) == 1, "[mp-off-high]");
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, stood) < 0.05F, "[mp-off-high] it has no way, and stays");
    // It walks on where it was going.
    match.Send(monster, {5.0F, 0.0F, 5.0F});
    match.Run(static_cast<int>(Ticks(0.5)));
    match.Send(monster, {5.0F, 9.0F, 12.0F});
    CHECK_MESSAGE(match.Searches(monster, 5.0) == 1, "[mp-off-high]");
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, {5.0F, 0.0F, 5.0F}) < 0.15F, "[mp-off-high] to the end of the way it had");
}

TEST_CASE("world: ways: where it has no way to a place it stands from the first step, and stays where it is put") {
    RouteMatch match(Puppet(701, kHome), kNothing);
    const K::EntityId monster = match.Out();
    const Math::Vec3 high{5.0F, 9.0F, 12.0F};
    match.Send(monster, high);
    match.Run(1);
    CHECK_MESSAGE((match.Route(monster).kind == PW::RouteKind::Nearest && match.Route(monster).ended), "[mp-none-stands] at once");
    const auto stays = [&](const Math::Vec3& at) {
        match.World().GetMut<PW::MonsterBody>(monster)->feet = at;
        CHECK_MESSAGE(match.Searches(monster, 2.0) == 1, "[mp-none-stands] once from there");
        CHECK_MESSAGE(OverGround(match.Stood(monster).feet, at) < 0.05F, "[mp-none-stands] it does not go back: " << OverGround(match.Stood(monster).feet, at));
    };
    // From where it stood without a way; and from a way it was on.
    stays({8.0F, 0.0F, 4.0F});
    match.Send(monster, {8.0F, 0.0F, 14.0F});
    match.Run(static_cast<int>(Ticks(0.5)));
    REQUIRE(match.Route(monster).kind == PW::RouteKind::Reaches);
    match.Send(monster, high);
    stays({12.0F, 0.0F, 5.0F});
}

TEST_CASE("world: ways: none is looked for by one that goes nowhere, by a dead one, nor while the game is not on") {
    RouteMatch match(Puppet(701, kHome), {kBlock});
    const K::EntityId monster = match.Out();
    CHECK_MESSAGE(match.Searches(monster, 0.5) == 0, "[mp-idle] it stands");
    *match.World().GetMut<PW::MonsterIntent>(monster) = PW::MonsterIntent{.aim = PW::MonsterAim::Face, .place = kBehind};
    CHECK_MESSAGE(match.Searches(monster, 0.5) == 0, "[mp-idle] it faces a place");
    match.Send(monster, kBehind);
    const std::uint64_t started = match.World().Resource<PW::MatchInfo>()->startTick;
    match.World().ResourceMut<PW::MatchInfo>()->startTick = ~std::uint64_t{0};
    CHECK_MESSAGE(match.Searches(monster, 0.5) == 0, "[mp-idle] the game is not on");
    match.World().ResourceMut<PW::MatchInfo>()->startTick = started;
    CHECK_MESSAGE(match.Searches(monster, 0.5) == 1, "[mp-idle] it is");
    match.World().GetMut<PW::MonsterHealth>(monster)->hp = 0;
    match.World().GetMut<PW::MonsterHealth>(monster)->deathTick = TickOf(match.World());
    match.Send(monster, {15.0F, 0.0F, 4.0F});
    CHECK_MESSAGE(match.Searches(monster, 0.5) == 0, "[mp-idle] it is dead");
}

TEST_CASE("world: ways: pushed over a corner it goes on to the next, not back") {
    RouteMatch match(Puppet(701, kHome), {kBlock});
    const K::EntityId monster = match.Out();
    match.Send(monster, kBehind);
    match.Run(1);
    const std::vector<Math::Vec3> corners = match.Route(monster).corners;
    REQUIRE((corners.size() > 2 && match.Route(monster).next == 1));
    const float length = OverGround(corners[0], corners[1]);
    match.World().GetMut<PW::MonsterBody>(monster)->feet = corners[1] + (corners[1] - corners[0]) * (0.5F / length);
    CHECK_MESSAGE(match.Searches(monster, 1.0 / 64.0) == 0, "[mp-corner-past] on its way still");
    CHECK_MESSAGE(match.Route(monster).next == 2, "[mp-corner-past]");
}

TEST_CASE("world: ways: on the top of a box it comes to a place there") {
    const Math::Aabb deck{{2.0F, 0.0F, 2.0F}, {8.0F, 2.0F, 12.0F}};
    RouteMatch match(Puppet(701, {5.0F, 2.0F, 4.0F}), {deck});
    const K::EntityId monster = match.Out();
    match.Send(monster, {5.0F, 2.0F, 9.0F});
    match.Run(static_cast<int>(Ticks(4.0)));
    CHECK_MESSAGE(match.Arrived(monster), "[mp-deck]");
}

TEST_CASE("world: ways: held by a wall it does not know it is not there, whoever is over it or before it") {
    // The place is in a box the surface does not know, and one stands on the box: he is not in its way.
    const Math::Aabb box{{10.0F, 0.0F, 8.0F}, {12.0F, 2.0F, 12.0F}};
    RouteMatch over(Puppet(701, {5.0F, 0.0F, 10.0F}) + ", " + Puppet(702, {10.5F, 2.0F, 10.0F}), {box}, kNothing);
    const K::EntityId below = over.Out(701);
    const Math::Vec3 inside{10.4F, 0.0F, 10.0F};
    over.Send(below, inside);
    over.Run(static_cast<int>(Ticks(5.0)));
    REQUIRE_MESSAGE(OverGround(over.Stood(below).feet, inside) < 1.0F, "a body's width from it");
    REQUIRE_MESSAGE(OverGround(over.Stood(below).feet, over.Stood(over.Out(702)).feet) < 1.1F, "under who stands there");
    CHECK_MESSAGE(!over.Arrived(below), "[mp-held-over]");
    // One behind the other at a wall, on their way: the first is not there, so the second is not either.
    const Math::Aabb wall{{10.0F, 0.0F, 0.0F}, {10.5F, 2.0F, 20.0F}};
    RouteMatch row(Puppet(701, {6.0F, 0.0F, 10.0F}) + ", " + Puppet(702, {4.8F, 0.0F, 10.0F}), {wall}, kNothing);
    const std::vector<K::EntityId> monsters{row.Out(701), row.Out(702)};
    for (const K::EntityId monster : monsters) row.Send(monster, {14.0F, 0.0F, 10.0F});
    row.Run(static_cast<int>(Ticks(5.0)));
    REQUIRE_MESSAGE(OverGround(row.Stood(monsters[0]).feet, row.Stood(monsters[1]).feet) < 1.1F, "against one another");
    for (const K::EntityId monster : monsters) CHECK_MESSAGE(!row.Arrived(monster), "[mp-held-row]");
}

TEST_CASE("world: ways: where it is it looks the way it is told, and else as it came") {
    const Math::Aabb wall{{0.0F, 0.0F, 10.0F}, {4.0F, 2.0F, 12.0F}};
    RouteMatch match(Puppet(701, kHome), {wall});
    const K::EntityId monster = match.Out();
    match.Send(monster, kHome - Math::Vec3{0.0F, 0.0F, 0.2F});
    match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(std::abs(match.Stood(monster).yaw) < 0.01F, "[mp-there-yaw] it does not turn to what it is at: " << match.Stood(monster).yaw);
    // As near as it can stand to a corner a player fits in.
    match.Send(monster, {0.25F, 0.0F, 9.75F});
    match.World().GetMut<PW::MonsterIntent>(monster)->yaw = 2.0F;
    match.Run(static_cast<int>(Ticks(6.0)));
    REQUIRE((match.Arrived(monster) && OverGround(match.Stood(monster).feet, {0.25F, 0.0F, 9.75F}) > sim::kArriveMetres));
    CHECK_MESSAGE(match.Stood(monster).yaw == doctest::Approx(2.0F), "[mp-there-yaw] as told");
}

TEST_CASE("world: ways: one is looked for when the place moves, when it is off it and when it is held, and not else") {
    RouteMatch match(Puppet(701, kHome), {kBlock});
    const K::EntityId monster = match.Out();
    match.Send(monster, kBehind);
    CHECK_MESSAGE(match.Searches(monster, 1.5) == 1, "[mp-again-not] one way to a place");
    // The place moves a little, then more.
    match.Send(monster, kBehind + Math::Vec3{0.4F, 0.0F, 0.0F});
    CHECK_MESSAGE(match.Searches(monster, 0.1) == 0, "[mp-again-moved]");
    match.Send(monster, kBehind + Math::Vec3{0.6F, 0.0F, 0.0F});
    CHECK_MESSAGE(match.Searches(monster, 0.1) == 1, "[mp-again-moved]");
    // Beside its way a little, then more.
    const Math::Vec3 on = match.Stood(monster).feet;
    const float outward = on.x < 5.0F ? -1.0F : 1.0F;
    match.World().GetMut<PW::MonsterBody>(monster)->feet.x += 0.7F * outward;
    CHECK_MESSAGE(match.Searches(monster, 1.0 / 64.0) == 0, "[mp-again-off]");
    match.World().GetMut<PW::MonsterBody>(monster)->feet.x += 0.7F * outward;
    CHECK_MESSAGE(match.Searches(monster, 1.0 / 64.0) == 1, "[mp-again-off]");
    // The place moves a little on the way: it goes to the end first.
    match.Send(monster, kBehind + Math::Vec3{0.6F, 0.0F, 0.45F});
    CHECK_MESSAGE(match.Searches(monster, 8.0) == 1, "[mp-again-end] once, at the end");
    CHECK_MESSAGE(OverGround(match.Stood(monster).feet, kBehind + Math::Vec3{0.6F, 0.0F, 0.45F}) <= sim::kArriveMetres, "[mp-again-end]");
    CHECK_MESSAGE(match.Searches(monster, 3.0) == 0, "[mp-again-not] there it stands");
}

TEST_CASE("world: ways: fallen from the floor its way is on, it looks for one from where it is") {
    const Math::Aabb deck{{2.0F, 0.0F, 2.0F}, {8.0F, 2.0F, 12.0F}};
    RouteMatch match(Puppet(701, {5.0F, 2.0F, 4.0F}), {deck});
    const K::EntityId monster = match.Out();
    match.Send(monster, {5.0F, 2.0F, 11.0F});
    REQUIRE(match.Searches(monster, 0.5) == 1);
    REQUIRE(match.Route(monster).kind == PW::RouteKind::Reaches);
    // Off the deck's side, and as near to its way over the ground as others push it.
    match.World().GetMut<PW::MonsterBody>(monster)->feet.y = 0.0F;
    CHECK_MESSAGE(match.Searches(monster, 1.0 / 64.0) == 1, "[mp-again-fell]");
}

TEST_CASE("world: ways: held by what the surface does not know it looks again once: from the same place it is the same way") {
    RouteMatch match(Puppet(701, kHome), {kBlock}, kNothing);
    const K::EntityId monster = match.Out();
    match.Send(monster, kBehind);
    // 3.5 m to the block, then held.
    CHECK_MESSAGE(match.Searches(monster, 1.5) == 1, "[mp-again-held]");
    CHECK_MESSAGE(match.Searches(monster, 4.0) == 1, "[mp-again-held]");
    CHECK_MESSAGE(TickOf(match.World()) - match.World().Get<PW::MonsterFooting>(monster)->progressTick > Ticks(3.0), "[mp-again-held] it does not come forward");
}

TEST_CASE("world: ways: a step looks for no more than its limit, for the longest waiting first; who waits is not held") {
    RouteMatch match(Puppet(701, kHome) + ", " + Puppet(702, {8.0F, 0.0F, 4.0F}) + ", " + Puppet(703, {11.0F, 0.0F, 4.0F}), kNothing, kNothing, kAway,
                     Limits(4096, 1));
    std::vector<K::EntityId> monsters{match.Out(701), match.Out(702), match.Out(703)};
    std::ranges::sort(monsters);
    const auto found = [&](const std::size_t i) { return match.Route(monsters[i]).foundTick; };
    const auto send = [&](const std::size_t i, const float z) { match.Send(monsters[i], {match.Stood(monsters[i]).feet.x, 0.0F, z}); };
    for (std::size_t i = 0; i < 3; ++i) send(i, 14.0F);
    match.Run(1);
    const std::uint64_t first = TickOf(match.World());
    CHECK_MESSAGE((found(0) == first && found(1) == 0U && found(2) == 0U), "[mp-step-limit] one a step");
    // The first asks again: it is after the others now.
    send(0, 16.0F);
    match.Run(1);
    CHECK_MESSAGE((found(0) == first && found(1) == first + 1 && found(2) == 0U), "[mp-step-order]");
    CHECK_MESSAGE(match.World().Get<PW::MonsterFooting>(monsters[2])->progressTick == first + 1, "[mp-step-waits] who has no way stands and is not held");
    CHECK_MESSAGE(match.Stood(monsters[0]).feet.z > 4.06F, "[mp-step-waits] who has one walks it on: " << match.Stood(monsters[0]).feet.z);
    match.Run(1);
    CHECK_MESSAGE((found(0) == first && found(2) == first + 2), "[mp-step-order]");
    match.Run(1);
    CHECK_MESSAGE(found(0) == first + 3, "[mp-step-order]");
    match.World().ResourceMut<PW::GameRules>()->arena.nav = Limits(4096, 1024);
    for (std::size_t i = 0; i < 3; ++i) send(i, 12.0F);
    match.Run(1);
    CHECK_MESSAGE((found(0) == first + 4 && found(1) == first + 4 && found(2) == first + 4), "[mp-step-limit] as many as fit");
    // A short search counts as 64.
    match.World().ResourceMut<PW::GameRules>()->arena.nav = Limits(4096, 128);
    for (std::size_t i = 0; i < 3; ++i) send(i, 5.0F);
    match.Run(1);
    CHECK_MESSAGE((found(0) == first + 5 && found(1) == first + 5 && found(2) == first + 4), "[mp-step-least] two");
}

TEST_CASE("world: ways: a search counts for a step as what it looked at") {
    // Round the block it looks at more than 200 squares.
    RouteMatch match(Puppet(701, kHome) + ", " + Puppet(702, {6.0F, 0.0F, 2.5F}) + ", " + Puppet(703, {3.0F, 0.0F, 2.5F}), {kBlock}, {kBlock}, kAway, Limits(4096, 200));
    std::vector<K::EntityId> monsters{match.Out(701), match.Out(702), match.Out(703)};
    std::ranges::sort(monsters);
    for (const K::EntityId monster : monsters) match.Send(monster, kBehind);
    match.Run(1);
    CHECK_MESSAGE((match.Route(monsters[0]).foundTick != 0U && match.Route(monsters[1]).foundTick == 0U), "[mp-step-looked]");
}

TEST_CASE("world: ways: where the search stopped at its limit it looks again, and gives up once that gets it no nearer") {
    RouteMatch open(Puppet(701, kHome), kNothing, kNothing, kAway, Limits(12, 1024));
    const K::EntityId walker = open.Out();
    open.Send(walker, {5.0F, 0.0F, 16.0F});
    open.Run(1);
    CHECK_MESSAGE(open.Route(walker).kind == PW::RouteKind::Unfinished, "[mp-limit]");
    CHECK_MESSAGE(open.Searches(walker, 7.0) >= 2, "[mp-limit]");
    CHECK_MESSAGE(open.Arrived(walker), "[mp-limit] a piece at a time");

    // In a bag open behind it: round it is more than the search looks at.
    const std::vector<Math::Aabb> bag{{{2.0F, 0.0F, 9.0F}, {8.0F, 2.0F, 9.5F}}, {{2.0F, 0.0F, 2.0F}, {2.5F, 2.0F, 9.0F}}, {{7.5F, 0.0F, 2.0F}, {8.0F, 2.0F, 9.0F}}};
    RouteMatch bagged(Puppet(701, kHome), bag, bag, kAway, Limits(60, 1024));
    const K::EntityId monster = bagged.Out();
    bagged.Send(monster, kBehind);
    bagged.Run(static_cast<int>(Ticks(4.0)));
    CHECK_MESSAGE(bagged.Route(monster).kind == PW::RouteKind::Nearest, "[mp-limit-gives-up]");
    CHECK_MESSAGE(bagged.Searches(monster, 3.0) == 0, "[mp-limit-gives-up]");
    CHECK_MESSAGE(TickOf(bagged.World()) - bagged.World().Get<PW::MonsterFooting>(monster)->progressTick > Ticks(2.0), "[mp-limit-gives-up] it is held there");
    // With the limit of a map it goes round.
    bagged.World().ResourceMut<PW::GameRules>()->arena.nav = Limits(4096, 1024);
    bagged.Send(monster, kBehind + Math::Vec3{0.6F, 0.0F, 0.0F});
    bagged.Run(static_cast<int>(Ticks(12.0)));
    CHECK_MESSAGE(bagged.Arrived(monster), "[mp-limit] the whole way");
}

TEST_CASE("world: ways: off the surface it goes straight, and finds its way once it is on it") {
    // No surface where it starts.
    const Math::Aabb gone{{2.0F, 0.0F, 2.0F}, {8.0F, 2.0F, 4.25F}};
    RouteMatch match(Puppet(701, kHome), {kBlock}, {kBlock, gone});
    const K::EntityId monster = match.Out();
    match.Send(monster, kBehind);
    match.Run(1);
    CHECK_MESSAGE(match.Route(monster).kind == PW::RouteKind::Straight, "[mp-start-off]");
    // On the surface again: before it comes to the block.
    match.Run(static_cast<int>(Ticks(1.2)));
    CHECK_MESSAGE(match.Route(monster).kind == PW::RouteKind::Reaches, "[mp-start-off]");
    CHECK_MESSAGE(match.Stood(monster).feet.z < 7.4F, "[mp-start-off] before the block: " << match.Stood(monster).feet.z);
    match.Run(static_cast<int>(Ticks(8.0)));
    CHECK_MESSAGE(match.Arrived(monster), "[mp-start-off]");
    // One that fits no surface goes straight all the way.
    match.World().ResourceMut<PW::WalkableGround>()->surfaces.clear();
    match.Send(monster, kHome);
    match.Run(static_cast<int>(Ticks(4.0)));
    CHECK_MESSAGE(match.Route(monster).kind == PW::RouteKind::Straight, "[mp-no-surface]");
    CHECK_MESSAGE(std::abs(match.Stood(monster).feet.z - 12.5F) < 0.05F, "[mp-no-surface] at the block: " << match.Stood(monster).feet.z);
}

TEST_CASE("world: ways: two that go to one place do not stand in one another, nor in a wall") {
    RouteMatch match(Point(701, "stalker", kHome, 0.0F) + ", " + Point(702, "stalker", {6.0F, 0.0F, 4.0F}, 0.0F), kNothing);
    const K::EntityId first = match.Out(701), second = match.Out(702);
    match.Disarm(first);
    match.Disarm(second);
    match.Put(match.shooter, {5.5F, 0.0F, 9.0F});
    float nearest = 10.0F;
    for (std::uint64_t step = 0; step < Ticks(7.0); ++step) {
        match.Run(1);
        nearest = std::min(nearest, OverGround(match.Stood(first).feet, match.Stood(second).feet));
    }
    CHECK_MESSAGE(nearest > 0.9F, "[mp-apart] " << nearest);

    const Math::Aabb wall{{0.0F, 0.0F, 10.0F}, {20.0F, 2.0F, 11.0F}};
    RouteMatch walled(Puppet(701, {5.0F, 0.0F, 9.48F}) + ", " + Puppet(702, {5.0F, 0.0F, 9.0F}) + ", " + Point(703, "post", {10.0F, 0.0F, 5.0F}, 0.0F) + ", " +
                          Puppet(704, {10.4F, 0.0F, 5.0F}),
                      {wall});
    const K::EntityId inner = walled.Out(701), outer = walled.Out(702), post = walled.Out(703), beside = walled.Out(704);
    walled.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(walled.Stood(inner).feet.z < 9.51F, "[mp-apart-wall] " << walled.Stood(inner).feet.z);
    CHECK_MESSAGE(OverGround(walled.Stood(inner).feet, walled.Stood(outer).feet) > 0.97F, "[mp-apart-wall]");
    CHECK_MESSAGE(OverGround(walled.Stood(post).feet, {10.0F, 0.0F, 5.0F}) == 0.0F, "[mp-apart-post] what does not walk stands fast");
    CHECK_MESSAGE(OverGround(walled.Stood(post).feet, walled.Stood(beside).feet) > 0.97F, "[mp-apart-post]");
    // Out of one another a step at a time, no faster than it walks.
    walled.World().GetMut<PW::MonsterBody>(beside)->feet = {10.1F, 0.0F, 5.0F};
    walled.Run(1);
    CHECK_MESSAGE(walled.Stood(beside).feet.x < 10.1F + 2.6F / 64.0F, "[mp-apart-pace] " << walled.Stood(beside).feet.x);
    // A body on the ground is in nobody's way.
    walled.World().GetMut<PW::MonsterHealth>(outer)->hp = 0;
    walled.World().GetMut<PW::MonsterHealth>(outer)->deathTick = TickOf(walled.World());
    walled.World().GetMut<PW::MonsterBody>(inner)->feet = walled.Stood(outer).feet + Math::Vec3{0.3F, 0.0F, 0.0F};
    const Math::Vec3 over = walled.Stood(inner).feet;
    walled.Run(static_cast<int>(Ticks(0.5)));
    CHECK_MESSAGE(OverGround(walled.Stood(inner).feet, over) < 0.01F, "[mp-apart-dead]");
}

TEST_CASE("world: ways: how far bodies that overlap are pushed") {
    using PW::CrowdStance;
    const auto body = [](const K::EntityId id, const Math::Vec3& feet, const CrowdStance stance = CrowdStance::Goes) {
        return PW::CrowdBody{id, feet, 1.5F, 0.5F, stance};
    };
    const auto pushes = PW::PushedApart(std::vector{body(1, {0.0F, 0.0F, 0.0F}), body(2, {0.0F, 0.0F, 0.6F}), body(3, {0.0F, 1.5F, 0.0F}), body(4, {0.0F, 0.0F, 1.6F})});
    CHECK_MESSAGE(pushes[0].z == doctest::Approx(-0.2F), "[mp-push] half of what they overlap by");
    CHECK_MESSAGE(pushes[1].z == doctest::Approx(0.2F), "[mp-push] and the other half");
    CHECK_MESSAGE((pushes[2].x == 0.0F && pushes[2].z == 0.0F), "[mp-push] one over the others");
    CHECK_MESSAGE((pushes[3].x == 0.0F && pushes[3].z == doctest::Approx(0.0F)), "[mp-push] one that only touches");
    const auto fast = PW::PushedApart(std::vector{body(1, {0.0F, 0.0F, 0.0F}, CrowdStance::Fixed), body(2, {0.0F, 0.0F, 0.6F}, CrowdStance::Stands),
                                                  body(3, {0.3F, 0.0F, 0.0F}, CrowdStance::Fixed)});
    CHECK_MESSAGE((fast[0].z == 0.0F && fast[2].x == 0.0F), "[mp-push] what has no legs");
    CHECK_MESSAGE(fast[1].z > 0.4F, "[mp-push] the other goes all the way");
    const auto after = PW::PushedApart(std::vector{body(1, {0.0F, 0.0F, 0.0F}, CrowdStance::Stands), body(2, {0.0F, 0.0F, 0.6F})});
    CHECK_MESSAGE((after[0].z == 0.0F && after[1].z == doctest::Approx(0.4F)), "[mp-push] who goes makes room for who stands");
    const auto same = PW::PushedApart(std::vector{body(2, {}), body(1, {})});
    CHECK_MESSAGE((same[0].x == doctest::Approx(-0.5F) && same[1].x == doctest::Approx(0.5F)), "[mp-push] in one place");
    const auto between = PW::PushedApart(std::vector{body(1, {0.0F, 0.0F, 0.0F}), body(2, {0.0F, 0.0F, 0.6F}), body(3, {0.0F, 0.0F, -0.6F})});
    CHECK_MESSAGE((between[0].z == doctest::Approx(0.0F) && between[1].z == doctest::Approx(0.2F) && between[2].z == doctest::Approx(-0.2F)), "[mp-push] one between two");
}

TEST_CASE("world: ways: how far one steps toward another") {
    const auto body = [](const K::EntityId id, const Math::Vec3& feet) { return PW::CrowdBody{id, feet, 1.5F, 0.5F, PW::CrowdStance::Goes}; };
    const auto left = [&](const Math::Vec3& other, const sim::GroundPoint& step) { return PW::ShortOfOthers(std::vector{body(1, {}), body(2, other)}, 0, step); };
    CHECK_MESSAGE(left({0.0F, 0.0F, 1.03F}, {0.0F, 0.05F}).z == doctest::Approx(0.03F), "[mp-short] as far as there is room");
    CHECK_MESSAGE(left({0.0F, 1.5F, 0.9F}, {0.0F, 0.05F}).z == 0.05F, "[mp-short] under one it goes on");
    CHECK_MESSAGE(left({0.5F, 0.0F, 0.0F}, {0.0F, 0.05F}).z == 0.05F, "[mp-short] well inside one, along him");
    CHECK_MESSAGE(left({0.5F, 0.0F, 0.0F}, {0.02F, 0.05F}).z == 0.0F, "[mp-short] and not toward him");
}

TEST_CASE("world: ways: the same inputs give the same steps") {
    const auto play = [] {
        RouteMatch match(Point(701, "stalker", kHome, 0.0F) + ", " + Point(702, "stalker", {8.0F, 0.0F, 4.0F}, 0.0F), {kBlock}, {kBlock}, kAway, Limits(4096, 64));
        std::vector<std::uint64_t> digests;
        for (int step = 0; step < 512; ++step) {
            const float angle = 0.01F * static_cast<float>(step);
            match.Put(match.shooter, {5.0F + 3.5F * std::sin(angle), 0.0F, 10.0F - 3.5F * std::cos(angle)});
            match.Run(1);
            const auto digest = GYO::Engine::Authority::Digest(match.World());
            REQUIRE(static_cast<bool>(digest));
            digests.push_back(*digest);
        }
        CHECK_MESSAGE(match.Route(match.Out(701)).foundTick != 0U, "they had ways to find");
        return digests;
    };
    CHECK_MESSAGE(play() == play(), "[mp-same]");
}

TEST_CASE("world: ways: two Clients see it go round the door where the Match has it, and have no way of their own") {
    const auto content = ContentAsShipped();
    Session session(2, 4, 0, content, {}, 60, std::nullopt, content, Survival());
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId monster = match.Get<PW::MonsterSlot>(PW::SceneEntity(701))->monster;
    // Out of sight of the players at their spawns.
    const Math::Vec3 behind{14.5F, 0.0F, 2.0F};
    match.GetMut<PW::MonsterBrain>(monster)->lastKnown = behind;
    match.GetMut<PW::MonsterBrain>(monster)->heard = true;
    const auto away = [&] { return OverGround(match.Get<PW::MonsterBody>(monster)->feet, behind); };
    float behindBy = 0.0F;
    for (int frame = 0; frame < 1600 && away() > sim::kArriveMetres; ++frame) {
        session.Frames(1);
        for (std::size_t client = 0; client < 2; ++client) {
            behindBy = std::max(behindBy, OverGround(session.Client(client).Get<PW::MonsterBody>(monster)->feet, match.Get<PW::MonsterBody>(monster)->feet));
        }
    }
    CHECK_MESSAGE(away() <= sim::kArriveMetres, "[mp-clients] it went there: " << away());
    CHECK_MESSAGE(behindBy < 0.5F, "[mp-clients] on its way it is nearly where the Match has it: " << behindBy);
    // There it looks about for 3.5 s at least: only its yaw turns.
    session.Frames(90);
    for (std::size_t client = 0; client < 2; ++client) {
        K::World& seen = session.Client(client);
        REQUIRE(seen.Get<PW::MonsterBody>(monster) != nullptr);
        CHECK_MESSAGE(OverGround(seen.Get<PW::MonsterBody>(monster)->feet, match.Get<PW::MonsterBody>(monster)->feet) == 0.0F, "[mp-clients] where it is");
        CHECK_MESSAGE(seen.Get<PW::MonsterRoute>(monster) == nullptr, "[mp-clients] its way is the Match's alone");
    }
}
