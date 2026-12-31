// Where a monster goes of its own (world/MonsterPatrol.hpp; pvp-monster-patrol declaration 9: D2 to D4, P1 to P4, P8, P9),
// from outside: the posts it goes to one after another, how long it rests at each, and what a point switches off. Between
// boxes of the tests' own, on a surface drawn over them.
#include <doctest/doctest.h>

#include "MonsterTestSupport.hpp"
#include "MonsterWayTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterPatrol.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include "engine/math/scalar/Angle.hpp"
#include "engine/navigation/NavMesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace Nav = GYO::Engine::Navigation;

using Places = std::vector<Math::Vec3>;

std::string Route(const Places& points, const std::string& atEnd, const std::string& more = "") {
    std::string all;
    for (const Math::Vec3& point : points) all += (all.empty() ? "" : ", ") + std::string(R"({"at": )") + At(point) + "}";
    return R"(, "route": {"points": [)" + all + R"(], "at_end": ")" + atEnd + "\"" + more + "}";
}
std::string Switched(const bool patrol, const bool investigate, const bool search) {
    const auto say = [](const std::string& name, const bool on) { return ", \"" + name + "\": " + (on ? "true" : "false"); };
    return say("patrol", patrol) + say("investigate", investigate) + say("search", search);
}
// How much later than its rest is over it may leave: at its next thought.
constexpr double kThought = 0.1 + 2.0 / 64.0;

// To the last bit.
bool Same(const Math::Vec3& a, const Math::Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

struct PatrolMatch : RouteMatch {
    K::EntityId monster = 0;
    explicit PatrolMatch(const std::string& objects, const std::vector<Math::Aabb>& boxes = {}, const Math::Vec3& from = kAway) : RouteMatch(objects, boxes, boxes, from) {
        monster = Out();
        Disarm(monster);
    }
    // One place it rested at: where it was going, where it stood and when, and for how long.
    struct Stop final {
        Math::Vec3 post{};
        Math::Vec3 feet{};
        std::uint64_t tick = 0;
        std::uint64_t rested = 0;
        friend bool operator==(const Stop& a, const Stop& b) { return Same(a.post, b.post) && Same(a.feet, b.feet) && a.tick == b.tick && a.rested == b.rested; }
    };
    const PW::MonsterPatrol& Patrol() { return *World().Get<PW::MonsterPatrol>(monster); }
    const Math::Vec3& Feet() { return Stood(monster).feet; }
    std::string Does() { return Doing(monster); }
    // Its next stops, each until it has left it: so many, or those of so long.
    std::vector<Stop> Stops(const std::size_t most, const double seconds) {
        std::vector<Stop> stops;
        bool resting = Does() == "rest";
        for (std::uint64_t step = 0; step < Ticks(seconds); ++step) {
            const Math::Vec3 post = Patrol().post;
            Run(1);
            const bool rests = Does() == "rest";
            if (rests && !resting) stops.push_back({.post = post, .feet = Feet(), .tick = TickOf(World())});
            if (!rests && resting && !stops.empty()) {
                stops.back().rested = TickOf(World()) - stops.back().tick;
                if (stops.size() == most) break;
            }
            resting = rests;
        }
        return stops;
    }
    template <class Done>
    bool Until(const Done& done, const double seconds) {
        for (std::uint64_t step = 0; step <= Ticks(seconds); ++step) {
            if (done()) return true;
            Run(1);
        }
        return false;
    }
    void Tell(const Math::Vec3& place) {
        PW::MonsterBrain& mind = *World().GetMut<PW::MonsterBrain>(monster);
        mind.lastKnown = place;
        mind.heard = true;
    }
    // Struck from place just now, by one it does not see.
    void Strike(const Math::Vec3& place) {
        PW::MonsterBrain& mind = *World().GetMut<PW::MonsterBrain>(monster);
        mind.lastKnown = place;
        mind.hurt = true;
    }
    void InFront(const float metres) {
        const PW::MonsterBody body = Stood(monster);
        Put(shooter, body.feet + Math::Vec3{metres * std::sin(body.yaw), 0.0F, metres * std::cos(body.yaw)});
    }
    void Uncover() { World().ResourceMut<PW::WalkableGround>()->surfaces.clear(); }
};

// Which of places each stop was to be at (-1: none of them).
std::vector<int> Order(const std::vector<PatrolMatch::Stop>& stops, const Places& places) {
    std::vector<int> order;
    for (const PatrolMatch::Stop& stop : stops) {
        const auto found = std::ranges::find_if(places, [&](const Math::Vec3& place) { return OverGround(place, stop.post) < 0.01F; });
        order.push_back(found == places.end() ? -1 : static_cast<int>(found - places.begin()));
    }
    return order;
}
std::string Said(const std::vector<int>& order) {
    std::string all;
    for (const int one : order) all += std::to_string(one) + " ";
    return all;
}
void RestedBetween(const std::vector<PatrolMatch::Stop>& stops, const double least, const double most) {
    REQUIRE(!stops.empty());
    for (const PatrolMatch::Stop& stop : stops) {
        CHECK_MESSAGE((stop.rested >= Ticks(least) && stop.rested <= Ticks(most + kThought)), "[mp2-rest] " << stop.rested);
    }
    CHECK_MESSAGE(std::ranges::any_of(stops, [&](const PatrolMatch::Stop& stop) { return stop.rested != stops.front().rested; }), "[mp2-rest] drawn each time");
}

constexpr Math::Vec3 kFirst{5.0F, 0.0F, 8.0F}, kSecond{9.0F, 0.0F, 8.0F};

// Walls round a place, their insides so far from it.
std::vector<Math::Aabb> Closed(const Math::Vec3& at, const float inside) {
    const float outside = inside + 0.3F;
    const auto wall = [&](const float x0, const float z0, const float x1, const float z1) {
        return Math::Aabb{{at.x + x0, 0.0F, at.z + z0}, {at.x + x1, 2.0F, at.z + z1}};
    };
    return {wall(-outside, -outside, outside, -inside), wall(-outside, inside, outside, outside), wall(-outside, -inside, -inside, inside),
            wall(inside, -inside, outside, inside)};
}

} // namespace

TEST_CASE("world: patrol: a point that says nothing has every behaviour on; what its brain has not is refused, but not when it is off") {
    const auto habits = [](const std::string& more) {
        RouteMatch match(Point(701, "stalker", kHome, 0.0F, more), {});
        return *match.World().Get<PW::MonsterHabits>(PW::SceneEntity(701));
    };
    const PW::MonsterHabits unsaid = habits("");
    CHECK_MESSAGE((unsaid.behaviours.all() && !unsaid.route), "[mp2-unsaid]");
    for (const std::string name : {"patrol", "investigate", "search"}) {
        const std::size_t behaviour = *sim::BehaviourNamed(name);
        CHECK_MESSAGE(habits(", \"" + name + "\": false").behaviours == sim::BehaviourSet{}.set().reset(behaviour), "[mp2-off] " << name);
        CHECK_MESSAGE(habits(", \"" + name + "\": true").behaviours.all(), "[mp2-on] " << name);
        for (const std::string spawn : {"puppet", "post"}) {
            CAPTURE(spawn);
            std::string error;
            CHECK_FALSE_MESSAGE(Read(Walkers(), Room(Point(701, spawn, kHome, 0.0F, ", \"" + name + "\": true")), error).has_value(), "[mp2-has-not] " << name);
            CHECK_MESSAGE(error.find("its spawn's brain has no '" + name + "'") != std::string::npos, "[mp2-has-not] " << error);
            CHECK_MESSAGE(Read(Walkers(), Room(Point(701, spawn, kHome, 0.0F, ", \"" + name + "\": false")), error).has_value(), "[mp2-has-not] " << error);
            CHECK_FALSE_MESSAGE(Read(Walkers(), Room(Point(701, spawn, kHome, 0.0F, Route({kFirst}, "back"))), error).has_value(), "[mp2-has-not] a route");
        }
    }
    const auto reads = [](const std::string& route) {
        std::string error;
        return Read(Walkers(), Room(Point(701, "stalker", kHome, 0.0F, route)), error).has_value();
    };
    CHECK_MESSAGE(reads(Route(Places(16, kFirst), "loop")), "[mp2-route]");
    CHECK_FALSE_MESSAGE(reads(Route(Places(17, kFirst), "loop")), "[mp2-route] too many");
    CHECK_FALSE_MESSAGE(reads(Route({}, "loop")), "[mp2-route] none");
    CHECK_FALSE_MESSAGE(reads(Route({kFirst}, "stay")), "[mp2-route] no such end");
    CHECK_FALSE_MESSAGE(reads(Route({kFirst}, "back", R"(, "rest_seconds": 2)")), "[mp2-route] one of the two");
    CHECK_FALSE_MESSAGE(reads(Route({kFirst}, "back", R"(, "rest_to_seconds": 2)")), "[mp2-route] one of the two");
    CHECK_FALSE_MESSAGE(reads(Route({kFirst}, "back", R"(, "rest_seconds": 3, "rest_to_seconds": 2)")), "[mp2-route] the longest under the shortest");
    CHECK_MESSAGE(reads(Route({kFirst}, "back", R"(, "rest_seconds": 2, "rest_to_seconds": 2)")), "[mp2-route]");
}

TEST_CASE("world: patrol: it goes from where it comes out to each point of its route and rests there: back the way it came, or round again") {
    const Places places{kHome, kFirst, kSecond};
    const auto walks = [](const std::string& atEnd, const std::string& more, const std::size_t stops) {
        PatrolMatch match(Point(701, "stalker", kHome, 0.0F, Route({kFirst, kSecond}, atEnd, more)));
        return match.Stops(stops, 90.0);
    };
    const std::string brief = R"(, "rest_seconds": 0.5, "rest_to_seconds": 1)";
    const auto back = walks("back", brief, 6), loop = walks("loop", brief, 5);
    CHECK_MESSAGE(Order(back, places) == (std::vector<int>{0, 1, 2, 1, 0, 1}), "[mp2-back] " << Said(Order(back, places)));
    CHECK_MESSAGE(Order(loop, places) == (std::vector<int>{0, 1, 2, 0, 1}), "[mp2-loop] " << Said(Order(loop, places)));
    for (const PatrolMatch::Stop& stop : back) CHECK_MESSAGE(OverGround(stop.feet, stop.post) <= sim::kArriveMetres + 0.01F, "[mp2-back] at it");
    RestedBetween(back, 0.5, 1.0);
    // As its brain says, when the route does not.
    RestedBetween(walks("back", "", 4), 2.0, 5.0);
    CHECK_MESSAGE(walks("back", brief, 6) == back, "[mp2-same]");
    // There it looks about from the way it came, not as it did where it rested before.
    const float came = std::atan2(kFirst.x - kHome.x, kFirst.z - kHome.z);
    PatrolMatch match(Point(701, "stalker", kHome, came - 2.0F, Route({kFirst}, "back")));
    REQUIRE(match.Until([&] { return match.Does() == "rest" && OverGround(match.Feet(), kFirst) <= sim::kArriveMetres + 0.01F; }, 40.0));
    CHECK_MESSAGE(std::abs(Math::WrapRadians(match.Patrol().restYaw - came)) < 0.2F, "[mp2-looks-from] " << match.Patrol().restYaw << " " << came);
}

TEST_CASE("world: patrol: one that rests twice where it is passes no point over") {
    PatrolMatch match(Point(701, "twice", kHome, 0.0F, Route({kFirst, kSecond}, "loop")));
    const auto stops = match.Stops(4, 60.0);
    CHECK_MESSAGE(Order(stops, {kHome, kFirst, kSecond}) == (std::vector<int>{0, 1, 2, 0}), "[mp2-twice] " << Said(Order(stops, {kHome, kFirst, kSecond})));
    // Sent home between its rests, and never to its post: that stays the same.
    PatrolMatch homely(Point(701, "twice", kHome, 0.0F, Route({kFirst, kSecond}, "loop")));
    sim::Brain& brain = homely.World().ResourceMut<PW::GameRules>()->brains[homely.Mind(homely.monster).brain];
    std::get<sim::GoTo>(std::ranges::find(brain.states, "stroll", &sim::BrainState::name)->action).place = sim::BrainPlace::Home;
    REQUIRE(homely.Until([&] { return homely.Does() == "again"; }, 10.0));
    CHECK_MESSAGE(homely.Patrol().stop == 0U, "[mp2-not-set-out] " << homely.Patrol().stop);
}

TEST_CASE("world: patrol: to a point nobody can stand near it does not set out, nor on along the way it was on") {
    const Math::Vec3 middle{11.0F, 0.0F, 11.0F};
    PatrolMatch match(Point(701, "stalker", kHome, 0.0F, Route({middle}, "back")), {{{7.5F, 0.0F, 7.5F}, {14.5F, 3.0F, 14.5F}}});
    REQUIRE(match.Until([&] { return OverGround(match.Patrol().post, middle) < 0.01F; }, 10.0));
    match.Tell({17.0F, 0.0F, 4.0F});
    REQUIRE(match.Until([&] { return match.Does() == "walk_off"; }, 40.0));
    REQUIRE(match.Until([&] { return match.Does() == "stroll"; }, 10.0));
    const Math::Vec3 at = match.Feet();
    REQUIRE_MESSAGE(OverGround(at, kHome) > 3.0F, "on its way home still");
    match.Run(static_cast<int>(Ticks(1.5)));
    CHECK_MESSAGE(OverGround(match.Feet(), at) < 0.1F, "[mp2-stays] " << OverGround(match.Feet(), at));
}

TEST_CASE("world: patrol: called away on the way to a point it goes there after all; called away as it rests, to the next") {
    PatrolMatch match(Point(701, "stalker", kHome, 0.0F, Route({kFirst, kSecond}, "back")));
    const Places places{kHome, kFirst, kSecond};
    const Math::Vec3 noise{8.0F, 0.0F, 5.0F};
    const auto calledAway = [&] {
        match.Tell(noise);
        REQUIRE(match.Until([&] { return match.Does() == "stare"; }, 0.3));
        REQUIRE(match.Until([&] { return match.Does() == "stroll"; }, 40.0));
    };
    REQUIRE(match.Until([&] { return match.Does() == "stroll" && OverGround(match.Feet(), kHome) > 1.5F; }, 10.0));
    calledAway();
    // Until it rests there: what it is called away from next.
    REQUIRE(match.Until([&] { return match.Does() == "rest"; }, 20.0));
    CHECK_MESSAGE(OverGround(match.Feet(), kFirst) <= sim::kArriveMetres + 0.01F, "[mp2-away-walking]");
    calledAway();
    const auto next = match.Stops(1, 30.0);
    CHECK_MESSAGE(Order(next, places) == std::vector<int>{2}, "[mp2-away-resting] " << Said(Order(next, places)));
}

TEST_CASE("world: patrol: a point it cannot stand at or get to holds it up, no more: it does the round, on a map without a surface too") {
    const Math::Aabb block{{3.0F, 0.0F, 8.0F}, {7.0F, 2.0F, 12.0F}};
    const Math::Vec3 closedIn{14.0F, 0.0F, 14.0F};
    std::vector<Math::Aabb> boxes = Closed(closedIn, 1.5F);
    boxes.push_back(block);
    // In the middle of the block, just in it, behind walls, and one it can get to.
    const Places places{kHome, {5.0F, 0.0F, 10.0F}, {5.0F, 0.0F, 8.4F}, closedIn, {9.0F, 0.0F, 4.0F}};
    for (const bool surface : {true, false}) {
        CAPTURE(surface);
        PatrolMatch match(Point(701, "stalker", kHome, 0.0F, Route({places.begin() + 1, places.end()}, "loop", R"(, "rest_seconds": 0.5, "rest_to_seconds": 1)")), boxes);
        if (!surface) match.Uncover();
        const auto stops = match.Stops(6, 120.0);
        CHECK_MESSAGE(Order(stops, places) == (std::vector<int>{0, 1, 2, 3, 4, 0}), "[mp2-unreachable] " << Said(Order(stops, places)));
        REQUIRE(stops.size() == 6U);
        for (const std::size_t reached : {std::size_t{4}, std::size_t{5}}) {
            CHECK_MESSAGE(OverGround(stops[reached].feet, stops[reached].post) <= sim::kArriveMetres + 0.01F, "[mp2-unreachable] " << reached);
        }
    }
}

TEST_CASE("world: patrol: off, it stands where it comes out for ten minutes and looks where its point does, whether a route is drawn or not") {
    const Math::Vec3 other{12.0F, 0.0F, 4.0F};
    PatrolMatch match(Stalker(701, kHome, 1.0F) + ", " + Stalker(702, other, -2.0F, Route({kSecond}, "loop")));
    const K::EntityId fellow = match.Out(702);
    match.Run(static_cast<int>(Ticks(1.0)));
    const PW::MonsterBody first = match.Stood(match.monster), beside = match.Stood(fellow);
    bool still = true;
    for (int second = 0; second < 60 * 10; ++second) {
        match.Run(static_cast<int>(Ticks(1.0)));
        const auto same = [](const PW::MonsterBody& a, const PW::MonsterBody& b) { return Same(a.feet, b.feet) && a.yaw == b.yaw; };
        still = still && same(match.Stood(match.monster), first) && same(match.Stood(fellow), beside);
    }
    CHECK_MESSAGE(still, "[mp2-guard]");
    CHECK_MESSAGE((OverGround(first.feet, kHome) < 0.01F && OverGround(beside.feet, other) < 0.01F), "[mp2-guard]");
    CHECK_MESSAGE((std::abs(first.yaw - 1.0F) < 0.01F && std::abs(beside.yaw + 2.0F) < 0.01F), "[mp2-guard] " << first.yaw << " " << beside.yaw);
}

TEST_CASE("world: patrol: whatever is switched off, it hunts whom it sees, gives him up, and is back at what it did within a minute") {
    const Math::Vec3 home{10.0F, 0.0F, 10.0F}, hidden{0.5F, 0.0F, 0.5F};
    for (int each = 0; each < 8; ++each) {
        const bool patrol = (each & 1) != 0, investigate = (each & 2) != 0, search = (each & 4) != 0;
        CAPTURE(patrol);
        CAPTURE(investigate);
        CAPTURE(search);
        PatrolMatch match(Point(701, "stalker", home, 0.0F, Switched(patrol, investigate, search)), {}, hidden);
        match.InFront(4.0F);
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "chase"; }, 5.0), "[mp2-eight] " << match.Does());
        match.Put(match.shooter, hidden);
        match.Run(static_cast<int>(Ticks(60.0)));
        if (patrol) {
            CHECK_MESSAGE((match.Does() == "stroll" || match.Does() == "rest"), "[mp2-eight] " << match.Does());
        } else {
            CHECK_MESSAGE(match.Does() == "calm", "[mp2-eight] " << match.Does());
            CHECK_MESSAGE(OverGround(match.Feet(), home) <= sim::kArriveMetres + 0.01F, "[mp2-eight] home");
        }
    }
}

TEST_CASE("world: patrol: one that investigates no sounds stays as it is while shots are fired beside it, and reacts when it is hit") {
    const Math::Vec3 at{10.0F, 0.0F, 10.0F}, behind{10.0F, 0.0F, 4.0F};
    for (const bool investigates : {true, false}) {
        CAPTURE(investigates);
        PatrolMatch match(Point(701, "stalker", at, 0.0F, Switched(false, investigates, true)), {}, behind);
        bool calm = true;
        for (int shot = 0; shot < 5; ++shot) {
            REQUIRE(match.Shoot(behind + Math::Vec3{0.0F, 1.6F, -3.0F}).target == 0U);
            match.Run(static_cast<int>(Ticks(0.2)));
            calm = calm && match.Does() == "calm" && !match.Mind(match.monster).lastKnown;
        }
        CHECK_MESSAGE(calm != investigates, "[mp2-deaf]");
        if (investigates) continue;
        REQUIRE(match.Shoot(at + Math::Vec3{0.0F, 0.75F, 0.0F}).target == match.monster);
        match.Run(static_cast<int>(Ticks(0.2)));
        CHECK_MESSAGE(match.Does() != "calm", "[mp2-deaf] hit");
        REQUIRE(match.Mind(match.monster).lastKnown.has_value());
        CHECK_MESSAGE(OverGround(*match.Mind(match.monster).lastKnown, behind) < 0.01F, "[mp2-deaf] it knows from where");
    }
}

TEST_CASE("world: patrol: one that does not search leaves where he was gone from alone, but comes to whoever hits it again and again") {
    const Math::Vec3 at{10.0F, 0.0F, 3.0F}, hidden{0.5F, 0.0F, 19.5F};
    for (const bool searches : {true, false}) {
        CAPTURE(searches);
        PatrolMatch match(Point(701, "stalker", at, 0.0F, Switched(false, true, searches)), {}, hidden);
        match.InFront(4.0F);
        REQUIRE(match.Until([&] { return match.Does() == "chase"; }, 5.0));
        // Off before it is with him: the last it sees is 7 m away.
        match.InFront(7.0F);
        match.Run(static_cast<int>(Ticks(0.1)));
        const Math::Vec3 gone = match.Body(match.shooter).feet;
        match.Put(match.shooter, hidden);
        float closest = 100.0F;
        for (std::uint64_t step = 0; step < Ticks(15.0); ++step) {
            match.Run(1);
            closest = std::min(closest, OverGround(match.Feet(), gone));
        }
        CHECK_MESSAGE((searches ? closest <= 0.5F : closest > 1.5F), "[mp2-no-search] " << closest);
    }
    const Math::Vec3 from{10.0F, 0.0F, 10.0F}, middle{10.0F, 0.0F, 16.0F};
    PatrolMatch match(Point(701, "stalker", middle, 0.0F, Switched(false, true, false)), {}, hidden);
    float closest = 100.0F;
    for (std::uint64_t step = 0; step < Ticks(10.0); ++step) {
        if (step % 15 == 0) match.Strike(from);
        match.Run(1);
        closest = std::min(closest, OverGround(match.Feet(), from));
    }
    CHECK_MESSAGE(closest <= 0.5F, "[mp2-no-search-hit] " << closest);
}

TEST_CASE("world: patrol: hit as it looks about where it came to, one that does not search stares that way and comes; one that does goes at once") {
    const Math::Vec3 from{5.0F, 0.0F, 10.0F};
    for (const bool searches : {true, false}) {
        CAPTURE(searches);
        PatrolMatch match(Point(701, "stalker", {10.0F, 0.0F, 3.0F}, 0.0F, Switched(false, false, searches)));
        match.Tell({14.0F, 0.0F, 8.0F});
        REQUIRE(match.Until([&] { return match.Does() == "peer"; }, 20.0));
        match.Strike(from);
        match.Run(static_cast<int>(Ticks(0.2)));
        CHECK_MESSAGE(match.Does() == (searches ? "walk" : "stare"), "[mp2-peer-hit] " << match.Does());
        CHECK_MESSAGE(match.Until([&] { return OverGround(match.Feet(), from) <= 0.5F; }, 15.0), "[mp2-peer-hit] it comes");
    }
}

TEST_CASE("world: patrol: without a route it goes about nearby: to places it can stand at, about where it came out, never far round") {
    const Math::Vec3 home{8.0F, 0.0F, 8.0F};
    const std::vector<Math::Aabb> boxes{{{9.5F, 0.0F, 6.0F}, {10.0F, 2.0F, 10.0F}}};
    const auto wanders = [&](const double seconds) {
        PatrolMatch match(Point(701, "stalker", home, 0.0F), boxes);
        return match.Stops(1000, seconds);
    };
    const auto stops = wanders(600.0);
    const Nav::NavMesh surface = DrawnOver(boxes);
    Nav::PathSearch search;
    REQUIRE(stops.size() > 40U);
    CHECK_MESSAGE(OverGround(stops.front().post, home) < 0.01F, "[mp2-wander] it begins where it came out");
    std::vector<PatrolMatch::Stop> all = stops;
    all.pop_back();
    RestedBetween(all, 2.0, 5.0);
    for (std::size_t i = 1; i < stops.size(); ++i) {
        const Math::Vec3& post = stops[i].post;
        CHECK_MESSAGE(OverGround(post, home) <= 5.001F, "[mp2-wander] about home: " << OverGround(post, home));
        CHECK_MESSAGE(OverGround(post, stops[i - 1].feet) >= 1.999F, "[mp2-wander] not a step aside");
        CHECK_MESSAGE(OverGround(stops[i].feet, post) <= sim::kArriveMetres + 0.01F, "[mp2-wander] it gets there");
        const auto way = Nav::FindPath(surface, search, home, post, {0.01F, 0.5F});
        REQUIRE_MESSAGE(way.has_value(), "[mp2-wander] one can stand there");
        CHECK_MESSAGE((way->end == Nav::PathEnd::Goal && way->length <= 10.001F), "[mp2-wander] " << way->length);
    }
    Places met;
    for (const PatrolMatch::Stop& stop : stops) {
        if (stop.tick > Ticks(60.0)) break;
        if (std::ranges::none_of(met, [&](const Math::Vec3& place) { return OverGround(place, stop.post) < 1.0F; })) met.push_back(stop.post);
    }
    CHECK_MESSAGE(met.size() >= 3U, "[mp2-wander] in a minute: " << met.size());
    CHECK_MESSAGE(wanders(60.0) == wanders(60.0), "[mp2-wander-same]");
}

TEST_CASE("world: patrol: without a route it stays out of the next room, and in its area with all of its way") {
    SUBCASE("the room behind the wall, from where it came out a long way round") {
        // In large squares, so few that no look stops short: how long the way is keeps it out, and nothing else.
        const Math::Vec3 home{7.5F, 0.0F, 5.5F}, across{10.5F, 0.0F, 7.0F};
        const std::vector<Math::Aabb> walls{{{8.5F, 0.0F, 0.0F}, {9.5F, 2.0F, 10.5F}}, {{0.0F, 0.0F, 12.5F}, {20.0F, 2.0F, 13.5F}}};
        PatrolMatch match(Point(701, "stalker", home, 0.0F), walls);
        match.World().ResourceMut<PW::WalkableGround>()->surfaces = {DrawnOver(walls, 1.0F)};
        const Nav::NavMesh surface = DrawnOver(walls, 1.0F);
        Nav::PathSearch search;
        const auto length = [&](const Math::Vec3& from, const Math::Vec3& to) {
            const auto way = Nav::FindPath(surface, search, from, to, PW::ReachOfEnds(surface), {.maxPolygons = 256});
            REQUIRE((way.has_value() && way->end == Nav::PathEnd::Goal));
            return way->length;
        };
        REQUIRE((OverGround(home, across) < 5.0F && length(home, across) > 11.0F));
        int close = 0;
        for (const PatrolMatch::Stop& stop : match.Stops(1000, 600.0)) {
            CHECK_MESSAGE(length(home, stop.post) <= 10.001F, "[mp2-next-room] " << length(home, stop.post));
            if (length(stop.feet, across) < 9.0F) ++close;
        }
        CHECK_MESSAGE(close > 10, "[mp2-next-room] from where it stood it was often not far: " << close);
    }
    SUBCASE("the other half of its area, whose way there leads out of it") {
        const Math::Vec3 home{5.0F, 0.0F, 6.0F};
        const std::vector<Math::Aabb> wall{{{7.0F, 0.0F, 3.7F}, {7.4F, 2.0F, 8.3F}}};
        const std::string area = R"(, {"id": 1101, "set": "areas", "data": {"at": [7, 0, 6], "yaw": 0, "size": [8, 4, 4]}})";
        for (const bool kept : {true, false}) {
            CAPTURE(kept);
            PatrolMatch match(Point(701, "stalker", home, 0.0F) + (kept ? area : ""), wall);
            const auto stops = match.Stops(1000, 150.0);
            REQUIRE(stops.size() > 10U);
            const bool within = std::ranges::all_of(stops, [](const PatrolMatch::Stop& stop) { return stop.post.x < 7.0F && stop.post.z >= 4.0F && stop.post.z <= 8.0F; });
            CHECK_MESSAGE(within == kept, "[mp2-wander-area]");
        }
    }
}

TEST_CASE("world: patrol: without a route, called away on its way it goes there after all; called away as it looks, it looks no more") {
    PatrolMatch match(Point(701, "stalker", {8.0F, 0.0F, 8.0F}, 0.0F));
    const Math::Vec3 noise{12.0F, 0.0F, 5.0F};
    REQUIRE(match.Until([&] { return match.Does() == "stroll" && OverGround(match.Patrol().post, {8.0F, 0.0F, 8.0F}) > 1.0F; }, 20.0));
    const Math::Vec3 to = match.Patrol().post;
    match.Tell(noise);
    REQUIRE(match.Until([&] { return match.Does() == "stare"; }, 0.3));
    REQUIRE(match.Until([&] { return match.Does() == "rest"; }, 60.0));
    CHECK_MESSAGE(OverGround(match.Feet(), to) <= sim::kArriveMetres + 0.01F, "[mp2-wander-away]");
    match.Tell(noise);
    Math::Vec3 at{};
    while (match.Does() != "stare") {
        // As if it had found none yet.
        PW::MonsterPatrol& patrol = *match.World().GetMut<PW::MonsterPatrol>(match.monster);
        patrol.postState = PW::PostState::Looking;
        patrol.tries = 0;
        at = patrol.post;
        match.Run(1);
        REQUIRE(match.Does() != "stroll");
    }
    match.Run(static_cast<int>(Ticks(0.5)));
    CHECK_MESSAGE(Same(match.Patrol().post, at), "[mp2-wander-away] it goes back to where it was going");
}

TEST_CASE("world: patrol: without a route, one that finds nowhere to go next goes home") {
    const Math::Vec3 home{8.0F, 0.0F, 8.0F};
    PatrolMatch match(Point(701, "stalker", home, 0.0F));
    REQUIRE(match.Until([&] { return match.Does() == "stroll" && OverGround(match.Patrol().post, home) > 1.0F; }, 20.0));
    // From here on every way is too long.
    match.World().ResourceMut<PW::GameRules>()->brains[match.Mind(match.monster).brain].wander->way = 0.1F;
    const auto stops = match.Stops(2, 40.0);
    REQUIRE_MESSAGE(stops.size() == 2U, "[mp2-gives-up] " << stops.size());
    CHECK_MESSAGE(OverGround(stops[0].feet, home) > 1.0F, "[mp2-gives-up] where it was going");
    CHECK_MESSAGE(OverGround(stops[1].feet, home) <= sim::kArriveMetres + 0.01F, "[mp2-gives-up] and home");

    // At home it draws eight, one a step, and rests to the end before it draws again.
    PatrolMatch there(Point(701, "stalker", home, 0.0F));
    sim::Wander& wander = *there.World().ResourceMut<PW::GameRules>()->brains[there.Mind(there.monster).brain].wander;
    wander.way = 0.1F;
    REQUIRE(there.Until([&] { return there.Patrol().postState == PW::PostState::Looking; }, 10.0));
    there.Run(6);
    CHECK_MESSAGE(there.Patrol().postState == PW::PostState::Looking, "[mp2-eight-draws]");
    there.Run(1);
    CHECK_MESSAGE(there.Patrol().postState == PW::PostState::Nowhere, "[mp2-eight-draws]");
    there.Run(static_cast<int>(Ticks(0.5)));
    CHECK_MESSAGE(there.Patrol().postState == PW::PostState::Nowhere, "[mp2-eight-draws] it rests on");
    // Where it can stand beside each place it draws is farther from home than it may go.
    wander = {.radius = 0.5F, .least = 0.1F, .way = 10.0F};
    there.World().ResourceMut<PW::WalkableGround>()->surfaces = {DrawnOver({{{7.7F, 0.0F, 7.7F}, {8.3F, 2.0F, 8.3F}}})};
    there.Run(static_cast<int>(Ticks(12.0)));
    CHECK_MESSAGE(Same(there.Patrol().post, home), "[mp2-too-far-aside] " << OverGround(there.Patrol().post, home));
}

TEST_CASE("world: patrol: without a route, where it goes next is about its home, wherever it stands") {
    const Math::Vec3 home{8.0F, 0.0F, 8.0F};
    PatrolMatch match(Point(701, "stalker", home, 0.0F));
    REQUIRE(match.Until([&] { return match.Does() == "stroll" && OverGround(match.Patrol().post, home) > 1.0F; }, 20.0));
    const Math::Vec3 going = match.Patrol().post;
    // From here on it may go so little a way from home that nothing about where it is going is near enough.
    sim::Wander& wander = *match.World().ResourceMut<PW::GameRules>()->brains[match.Mind(match.monster).brain].wander;
    wander.radius = 0.45F;
    wander.least = 0.1F;
    REQUIRE_MESSAGE(match.Until([&] { return !Same(match.Patrol().post, going); }, 40.0), "[mp2-about-home]");
    CHECK_MESSAGE(OverGround(match.Patrol().post, home) <= 0.45F, "[mp2-about-home]");
    CHECK_FALSE_MESSAGE(Same(match.Patrol().post, home), "[mp2-about-home] it found a place, and did not give up");
}

TEST_CASE("world: patrol: one whose point is over the floor it drops to goes about as any other") {
    PatrolMatch match(Point(701, "stalker", {8.0F, 0.75F, 8.0F}, 0.0F));
    const auto stops = match.Stops(4, 60.0);
    REQUIRE_MESSAGE(stops.size() == 4U, "[mp2-high] " << stops.size());
    CHECK_MESSAGE(OverGround(stops[1].feet, stops[0].feet) > 1.0F, "[mp2-high]");
}

TEST_CASE("world: patrol: one that goes about takes notice as one that stands does: of whom it sees, a shot, and being hit") {
    const auto turnsTo = [](const std::string& more, const int what) {
        PatrolMatch match(Point(701, "stalker", {8.0F, 0.0F, 8.0F}, 0.0F, more));
        match.Run(static_cast<int>(Ticks(9.0)));
        const std::string before = match.Does();
        if (what == 0) match.InFront(3.0F);
        if (what == 1) match.Tell(kAway);
        if (what == 2) match.Strike(kAway);
        REQUIRE(match.Until([&] { return match.Does() != before && match.Does() != "stroll" && match.Does() != "rest"; }, 3.0));
        return match.Does();
    };
    const std::vector<std::string> expected{"stare", "stare", "walk"};
    for (int what = 0; what < 3; ++what) {
        CAPTURE(what);
        CHECK_MESSAGE(turnsTo("", what) == expected[static_cast<std::size_t>(what)], "[mp2-same-temper]");
        CHECK_MESSAGE(turnsTo(kOnGuard, what) == expected[static_cast<std::size_t>(what)], "[mp2-same-temper]");
    }
}

TEST_CASE("world: patrol: with nowhere to go it stays and looks about, always from the same way") {
    // The farthest it looks either way from yaw while it runs for so long.
    const auto looks = [](PatrolMatch& match, const float yaw, const double seconds) {
        std::pair<float, float> sides{0.0F, 0.0F};
        for (std::uint64_t step = 0; step < Ticks(seconds); ++step) {
            match.Run(1);
            if (match.Does() != "rest") continue;
            const float turned = Math::WrapRadians(match.Stood(match.monster).yaw - yaw) / kDegree;
            sides = {std::min(sides.first, turned), std::max(sides.second, turned)};
        }
        return sides;
    };
    const auto both = [](const std::pair<float, float>& sides) { return sides.first < -55.0F && sides.first > -61.0F && sides.second > 55.0F && sides.second < 61.0F; };
    for (const bool closed : {true, false}) {
        CAPTURE(closed);
        PatrolMatch match(Point(701, "stalker", kHome, 1.0F), closed ? Closed(kHome, 0.8F) : std::vector<Math::Aabb>{});
        if (!closed) match.Uncover();
        match.Run(static_cast<int>(Ticks(150.0)));
        const auto sides = looks(match, 1.0F, 30.0);
        CHECK_MESSAGE(both(sides), "[mp2-nowhere] " << sides.first << " " << sides.second);
        CHECK_MESSAGE(OverGround(match.Feet(), kHome) <= sim::kArriveMetres + 0.01F, "[mp2-nowhere]");
    }
    // Shut in elsewhere than where it came out, with room to turn alone: it cannot get to any place near home.
    const Math::Vec3 cell{12.125F, 0.0F, 12.125F};
    PatrolMatch match(Point(701, "stalker", kHome, 1.0F), Closed(cell, 0.58F));
    match.World().GetMut<PW::MonsterBody>(match.monster)->feet = cell;
    REQUIRE(match.Until([&] { return match.Does() == "stroll"; }, 20.0));
    REQUIRE(match.Until([&] { return match.Does() == "rest"; }, 20.0));
    const float yaw = match.Patrol().restYaw;
    for (int second = 0; second < 90; ++second) {
        match.Run(static_cast<int>(Ticks(1.0)));
        CHECK_MESSAGE(match.Patrol().restYaw == yaw, "[mp2-nowhere-else] " << match.Patrol().restYaw - yaw);
    }
}
