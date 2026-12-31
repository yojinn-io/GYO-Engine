// The places a monster picks about where it last knew somebody to be (sim::RingPlace, world/MonsterPatrol.hpp;
// pvp-monster-melee-brains declaration 6.1: A1 to A4, A6 to A7), from outside: where they are, the way it walks to them, how
// it looks about between them, and what puts them out of its mind. Brains of the tests' own, between boxes of their own.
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
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace Nav = GYO::Engine::Navigation;

constexpr double kOneStep = static_cast<double>(kStep) / 1e9;
// How much later than its time is over it may turn to something else: at its next thought.
constexpr double kThought = 0.1 + 2.0 * kOneStep;
// The longest it looks about.
constexpr double kLongest = 1.5;

const std::string kLook = R"({"name": "look", "do": {"action": "rest", "degrees": [0, -70, 70], "hold_seconds": 0.1, "seconds": 1.2, "to_seconds": 1.5, "next": "nearby"},
    "to": [{"state": "go", "when": [{"is": "rested"}]}]})";
const std::string kGo = R"({"name": "go", "do": {"action": "go", "to": "nearby"},
    "to": [{"state": "look", "when": [{"is": "arrived"}]}, {"state": "look", "when": [{"is": "stuck", "seconds": 1}]}]})";
const std::string kLookFirst = kLook + ", " + kGo, kGoFirst = kGo + ", " + kLook;

std::string Ring(const float from, const float to, const float least, const float way) {
    return R"("places": [{"name": "nearby", "about": "last_known", "from_metres": )" + std::to_string(from) + R"(, "to_metres": )" + std::to_string(to) +
           R"(, "least_metres": )" + std::to_string(least) + R"(, "way_metres": )" + std::to_string(way) + "}]";
}
constexpr const char* kBlindHead = R"({"version": 5, "id": "puppet", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 1, "from_metres": 0, "to_metres": 0.1}]}, "hearing": 0, )";
// It stands until it hears something, and then searches for so long, or until it is struck.
std::string Searcher(const std::string& ring, const std::string& steps, const double seconds = 1000.0) {
    return kBlindHead + ring + R"(, "states": [{"name": "calm", "do": {"action": "stand"}, "to": [{"state": "circle", "when": [{"is": "heard"}]}]},
        {"name": "circle", "to": [{"state": "calm", "when": [{"is": "hurt"}]}, {"state": "calm", "when": [{"is": "in_state", "seconds": )" + std::to_string(seconds) +
           R"(}]}], "steps": [)" + steps + "]}]}";
}

bool Same(const Math::Vec3& a, const Math::Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

struct PlacesMatch : RouteMatch {
    K::EntityId monster = 0;
    PlacesMatch(const std::string& objects, const std::string& brain, const std::vector<Math::Aabb>& boxes = {}, const Math::Vec3& from = kAway)
        : RouteMatch(objects, boxes, boxes, from), monster(Out()) {
        std::string error;
        auto read = sim::ParseBrain(brain, error);
        REQUIRE_MESSAGE(read.has_value(), error);
        World().ResourceMut<PW::GameRules>()->brains[Mind(monster).brain] = std::move(*read);
        World().GetMut<PW::MonsterBrain>(monster)->standing.reset();
        // In squares so large that no look stops short of the far side.
        World().ResourceMut<PW::WalkableGround>()->surfaces = {DrawnOver(boxes, 0.5F)};
    }
    const Nav::NavMesh& Surface() { return World().Resource<PW::WalkableGround>()->surfaces.front(); }
    const PW::MonsterPatrol& Patrol() { return *World().Get<PW::MonsterPatrol>(monster); }
    std::optional<Math::Vec3> Picked() { return Patrol().pick ? Patrol().pick->at : std::nullopt; }
    const Math::Vec3& Feet() { return Stood(monster).feet; }
    std::string Does() { return Doing(monster); }
    void Tell(const std::optional<Math::Vec3>& place) {
        World().GetMut<PW::MonsterBrain>(monster)->lastKnown = place;
        World().GetMut<PW::MonsterBrain>(monster)->heard = true;
    }
    template <class Done>
    bool Until(const Done& done, const double seconds) {
        for (std::uint64_t step = 0; step <= Ticks(seconds); ++step) {
            if (done()) return true;
            Run(1);
        }
        return false;
    }
    // It is on its way, and not nearly there.
    bool Goes() { return Does() == "go" && Picked() && OverGround(Feet(), *Picked()) > 1.5F; }
    // Each place it picks while it runs for so long, but where it stood as it found none; and where it stood.
    struct Pick final {
        Math::Vec3 at{};
        Math::Vec3 from{};
        std::uint64_t tick = 0;
        friend bool operator==(const Pick& a, const Pick& b) { return Same(a.at, b.at) && Same(a.from, b.from) && a.tick == b.tick; }
    };
    template <class Each>
    std::vector<Pick> Picks(const double seconds, const Each& each) {
        std::vector<Pick> picks;
        std::optional<Math::Vec3> before = Picked();
        for (std::uint64_t step = 0; step < Ticks(seconds); ++step) {
            Run(1);
            const std::optional<Math::Vec3> now = Picked();
            if (now && !(before && Same(*before, *now)) && OverGround(*now, Feet()) > 0.5F) picks.push_back({*now, Feet(), TickOf(World())});
            before = now;
            each(picks);
        }
        return picks;
    }
    std::vector<Pick> Picks(const double seconds) {
        return Picks(seconds, [](const std::vector<Pick>&) {});
    }
    Nav::Path Way(const Pick& pick) {
        Nav::PathSearch search;
        auto way = Nav::FindPath(Surface(), search, pick.from, pick.at, PW::ReachOfEnds(Surface()));
        REQUIRE_MESSAGE((way.has_value() && way->end == Nav::PathEnd::Goal), "one can walk there");
        return std::move(*way);
    }
};

// How near a way comes to a place, looked at every hundredth of each stretch.
float Nearest(const Nav::Path& way, const Math::Vec3& place) {
    float nearest = OverGround(way.points.front(), place);
    for (std::size_t i = 1; i < way.points.size(); ++i) {
        for (int part = 1; part <= 100; ++part) {
            const Math::Vec3 at = way.points[i - 1] + (way.points[i] - way.points[i - 1]) * (static_cast<float>(part) / 100.0F);
            nearest = std::min(nearest, OverGround(at, place));
        }
    }
    return nearest;
}

} // namespace

TEST_CASE("world: places: each it picks is in the ring about where it knew somebody last, a walk it can make and one worth making") {
    const Math::Vec3 centre{11.0F, 0.0F, 11.0F};
    PlacesMatch match(Puppet(701, {4.0F, 0.0F, 4.0F}), Searcher(Ring(2.0F, 6.0F, 2.0F, 12.0F), kLookFirst), {{{9.0F, 0.0F, 12.0F}, {11.0F, 2.0F, 14.0F}}});
    match.Tell(centre);
    const auto picks = match.Picks(120.0);
    REQUIRE_MESSAGE(picks.size() > 15U, "[mb-ring] " << picks.size());
    for (const PlacesMatch::Pick& pick : picks) {
        const float away = OverGround(pick.at, centre), outside = std::max(OverGround(pick.from, centre) - 6.0F, 0.0F);
        CHECK_MESSAGE((away >= 1.999F && away <= 6.001F), "[mb-ring] " << away);
        CHECK_MESSAGE(OverGround(pick.at, pick.from) >= 1.999F, "[mb-ring] not a step aside");
        CHECK_MESSAGE(match.Way(pick).length <= 12.01F + outside, "[mb-ring] " << match.Way(pick).length);
    }
}

TEST_CASE("world: places: one of an area picks none outside it") {
    const std::string area = R"(, {"id": 1101, "set": "areas", "data": {"at": [7, 0, 6], "yaw": 0, "size": [8, 4, 4]}})";
    for (const bool kept : {true, false}) {
        CAPTURE(kept);
        PlacesMatch match(Puppet(701, {5.0F, 0.0F, 6.0F}) + (kept ? area : ""), Searcher(Ring(1.0F, 4.0F, 1.0F, 12.0F), kLookFirst));
        match.Tell(Math::Vec3{7.0F, 0.0F, 6.0F});
        const auto picks = match.Picks(60.0);
        REQUIRE_MESSAGE(picks.size() > 10U, "[mb-area] " << picks.size());
        const bool within = std::ranges::all_of(picks, [](const PlacesMatch::Pick& pick) { return pick.at.z >= 4.0F && pick.at.z <= 8.0F; });
        CHECK_MESSAGE(within == kept, "[mb-area]");
    }
}

TEST_CASE("world: places: on its way it comes no nearer to the middle than the ring, or than it was; from far off it comes to the ring") {
    constexpr float kInner = 5.0F;
    const auto goesAbout = [&](const Math::Vec3& from, const Math::Vec3& centre, const std::size_t least, const Math::Vec3& shooter = kAway) {
        CAPTURE(from.x);
        PlacesMatch match(Puppet(701, from), Searcher(Ring(kInner, 9.0F, 3.0F, 16.0F), kLookFirst), {}, shooter);
        match.Tell(centre);
        const auto mayBe = [&](const PlacesMatch::Pick& pick) { return std::min(kInner, OverGround(pick.from, centre)); };
        // How much nearer than it may its feet came.
        float over = 0.0F;
        const auto picks = match.Picks(60.0, [&](const std::vector<PlacesMatch::Pick>& so) {
            if (!so.empty()) over = std::max(over, mayBe(so.back()) - OverGround(match.Feet(), centre));
        });
        REQUIRE_MESSAGE(picks.size() >= least, "[mb-inner] " << picks.size());
        CHECK_MESSAGE(OverGround(picks.front().from, from) < 0.1F, "[mb-inner] the first from where it began");
        for (const PlacesMatch::Pick& pick : picks) {
            const float nearest = Nearest(match.Way(pick), centre);
            CHECK_MESSAGE(nearest >= mayBe(pick) - 0.01F, "[mb-inner] " << nearest << " of " << mayBe(pick));
        }
        CHECK_MESSAGE(over <= 0.5F, "[mb-inner-walked] " << over);
        const float ends = OverGround(match.Feet(), centre);
        CHECK_MESSAGE((ends >= kInner - 0.5F && ends <= 9.0F + 0.5F), "[mb-inner] in the ring at last: " << ends);
    };
    goesAbout({10.0F, 0.0F, 3.0F}, {10.0F, 0.0F, 10.0F}, 5);
    // From inside it: out, without crossing the middle.
    goesAbout({10.0F, 0.0F, 8.0F}, {10.0F, 0.0F, 10.0F}, 2);
    const Math::Vec3 corner{1.0F, 0.0F, 1.0F}, other{19.0F, 0.0F, 19.0F};
    REQUIRE(OverGround(corner, other) > 25.0F);
    goesAbout(other, corner, 1, {1.0F, 0.0F, 19.0F});
}

TEST_CASE("world: places: where it finds none it looks about once more where it stands, soon") {
    const Math::Vec3 at{10.0F, 0.0F, 10.0F}, aside{13.0F, 0.0F, 10.0F};
    for (const std::string why : {"no surface", "too long a way", "nobody known"}) {
        CAPTURE(why);
        const std::string ring = Ring(0.0F, 6.0F, 2.0F, why == "too long a way" ? 0.1F : 12.0F);
        const auto begin = [&](PlacesMatch& match) {
            if (why == "no surface") match.World().ResourceMut<PW::WalkableGround>()->surfaces.clear();
            match.Tell(why == "nobody known" ? std::nullopt : std::optional(aside));
        };
        PlacesMatch match(Puppet(701, at), Searcher(ring, kLookFirst));
        begin(match);
        REQUIRE(match.Until([&] { return match.Does() == "look"; }, 0.3));
        const std::uint64_t first = TickOf(match.World());
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "go"; }, kLongest + kThought), "[mb-none]");
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "look"; }, 2.0 * kThought), "[mb-none]");
        CHECK_MESSAGE(TickOf(match.World()) - first <= Ticks(kLongest + 3.0 * kThought), "[mb-none] " << TickOf(match.World()) - first);
        CHECK_MESSAGE(OverGround(match.Feet(), at) < 0.01F, "[mb-none] where it stands");
        // And as it goes without having looked about: eight draws, one a step.
        PlacesMatch goes(Puppet(701, at), Searcher(ring, kGoFirst));
        begin(goes);
        REQUIRE(goes.Until([&] { return goes.Does() == "go"; }, 0.3));
        CHECK_MESSAGE(goes.Until([&] { return goes.Does() == "look"; }, 8.0 * kOneStep + 2.0 * kThought), "[mb-none] it does not wait for one");
    }
}

TEST_CASE("world: places: called away on its round it goes on to the same point after the search, whose rests are as long as its brain says") {
    const Math::Vec3 first{5.0F, 0.0F, 8.0F};
    const auto points = [](const Math::Vec3& a, const Math::Vec3& b) { return R"([{"at": )" + At(a) + R"(}, {"at": )" + At(b) + "}]"; };
    const std::string heard = R"({"state": "circle", "when": [{"is": "heard"}]})";
    PlacesMatch match(Point(701, "twice", kHome, 0.0F, R"(, "route": {"points": )" + points(first, {9.0F, 0.0F, 8.0F}) + R"(, "at_end": "loop", "rest_seconds": 3, "rest_to_seconds": 3})"),
                      kBlindHead + Ring(0.0F, 4.0F, 1.0F, 12.0F) + R"(, "behaviours": {"patrol": true}, "wander": {"radius_metres": 5, "least_metres": 2, "way_metres": 10}, "states": [
        {"name": "calm", "do": {"action": "stand"}, "to": [{"state": "stroll", "when": [{"is": "has", "behaviour": "patrol"}]}, {"state": "stroll", "when": [{"is": "hurt"}]}]},
        {"name": "stroll", "do": {"action": "go", "to": "post"}, "to": [)" + heard + R"(, {"state": "rest", "when": [{"is": "arrived"}]}]},
        {"name": "rest", "do": {"action": "rest", "degrees": [0], "hold_seconds": 1, "seconds": 0.5}, "to": [)" + heard + R"(, {"state": "stroll", "when": [{"is": "rested"}]}]},
        {"name": "circle", "to": [{"state": "stroll", "when": [{"is": "in_state", "seconds": 8}]}], "steps": [)" + kLookFirst + "]}]}");
    REQUIRE(match.Until([&] { return match.Does() == "stroll" && OverGround(match.Patrol().post, first) < 0.01F && OverGround(match.Feet(), kHome) > 1.5F; }, 15.0));
    match.Tell(Math::Vec3{10.0F, 0.0F, 5.0F});
    REQUIRE(match.Until([&] { return match.Does() == "look"; }, 0.3));
    int looks = 0;
    std::uint64_t since = TickOf(match.World());
    std::string before = "look";
    while (before != "stroll") {
        match.Run(1);
        const std::string does = match.Does();
        if (before == "look" && does == "go") {
            ++looks;
            CHECK_MESSAGE(TickOf(match.World()) - since <= Ticks(kLongest + kThought), "[mb-round] not the route's 3 s: " << TickOf(match.World()) - since);
        }
        if (does != before) since = TickOf(match.World());
        before = does;
        REQUIRE_MESSAGE(TickOf(match.World()) - since < Ticks(10.0), before);
    }
    CHECK_MESSAGE(looks >= 2, "[mb-round] " << looks);
    CHECK_MESSAGE((match.Patrol().stop == 1U && OverGround(match.Patrol().post, first) < 0.01F), "[mb-round] stop " << match.Patrol().stop);
    CHECK_MESSAGE(!match.Patrol().pick.has_value(), "[mb-round] and thinks no more of the search");
    REQUIRE(match.Until([&] { return match.Does() == "rest"; }, 15.0));
    CHECK_MESSAGE(OverGround(match.Feet(), first) <= sim::kArriveMetres + 0.01F, "[mb-round]");
}

TEST_CASE("world: places: a search begins with a place of its own; what it hears on its way or as it looks about counts from the next place on") {
    const Math::Vec3 one{5.0F, 0.0F, 14.0F}, two{15.0F, 0.0F, 6.0F};
    const std::string ring = Ring(0.0F, 4.0F, 2.0F, 12.0F);
    const auto about = [](const std::optional<Math::Vec3>& picked, const Math::Vec3& centre) { return picked && OverGround(*picked, centre) <= 4.001F; };
    PlacesMatch match(Puppet(701, {10.0F, 0.0F, 10.0F}), Searcher(ring, kGoFirst));
    match.Tell(one);
    REQUIRE(match.Until([&] { return match.Goes() && OverGround(match.Feet(), {10.0F, 0.0F, 10.0F}) > 0.5F; }, 10.0));
    REQUIRE(about(match.Picked(), one));
    // The search is over before it is there, and another begins.
    match.World().GetMut<PW::MonsterBrain>(match.monster)->hurt = true;
    REQUIRE(match.Until([&] { return match.Does() == "calm"; }, 0.3));
    CHECK_MESSAGE(!match.Picked().has_value(), "[mb-anew]");
    match.Tell(two);
    REQUIRE(match.Until([&] { return match.Does() == "go"; }, 0.3));
    CHECK_MESSAGE(match.Until([&] { return match.Goes(); }, 0.5), "[mb-anew] it does not take it that it is there");
    CHECK_MESSAGE(about(match.Picked(), two), "[mb-anew] not where it was going before");

    const std::optional<Math::Vec3> going = match.Picked();
    REQUIRE(going.has_value());
    match.Tell(one);
    bool same = true;
    REQUIRE(match.Until([&] {
        if (match.Does() == "look") return true;
        same = same && match.Picked() && Same(*match.Picked(), *going);
        return false;
    }, 15.0));
    CHECK_MESSAGE(same, "[mb-goes-on]");
    CHECK_MESSAGE(OverGround(match.Feet(), *going) <= sim::kArriveMetres + 0.01F, "[mb-goes-on] to its end");
    REQUIRE(match.Until([&] { return match.Picked().has_value(); }, 0.5));
    CHECK_MESSAGE(about(match.Picked(), one), "[mb-goes-on] and from there about the new one");
    const std::uint64_t until = match.Patrol().pick->restUntil;
    match.Tell(two);
    match.Run(static_cast<int>(Ticks(0.3)));
    CHECK_MESSAGE((match.Does() == "look" && match.Patrol().pick->restUntil == until), "[mb-goes-on] it looks about no longer");

    // Told every sixth of a second, by turns of two places: it gets to each it picks, and searches no longer for it.
    PlacesMatch busy(Puppet(701, {10.0F, 0.0F, 10.0F}), Searcher(ring, kGoFirst, 12.0));
    busy.Tell(one);
    REQUIRE(busy.Until([&] { return busy.Does() == "go"; }, 0.3));
    const std::uint64_t began = TickOf(busy.World());
    int reached = 0;
    std::optional<Math::Vec3> to;
    for (int step = 0; busy.Does() != "calm" && step < static_cast<int>(Ticks(20.0)); ++step) {
        if (step % 10 == 0) busy.Tell(step % 20 == 0 ? two : one);
        const std::string before = busy.Does();
        if (before == "go") to = busy.Picked();
        busy.Run(1);
        if (before != "go" || busy.Does() != "look") continue;
        ++reached;
        REQUIRE(to.has_value());
        CHECK_MESSAGE(OverGround(busy.Feet(), *to) <= sim::kArriveMetres + 0.05F, "[mb-busy] " << OverGround(busy.Feet(), *to));
    }
    CHECK_MESSAGE(reached >= 1, "[mb-busy]");
    const std::uint64_t searched = TickOf(busy.World()) - began;
    CHECK_MESSAGE((searched >= Ticks(12.0) - 8U && searched <= Ticks(12.0 + kThought)), "[mb-busy] " << searched);
}

TEST_CASE("world: places: as it looks about it turns first to the middle, then as far to either side, whichever way it came") {
    const Math::Vec3 centre{10.0F, 0.0F, 10.0F};
    // It looks along +Z, and the middle is to its side.
    PlacesMatch match(Puppet(701, {3.0F, 0.0F, 10.0F}), Searcher(Ring(5.0F, 9.0F, 3.0F, 16.0F), kLookFirst));
    match.Tell(centre);
    int looks = 0, turned = 0;
    for (; looks < 5; ++looks) {
        REQUIRE(match.Until([&] { return match.Does() == "look"; }, 15.0));
        const auto aside = [&] { return Math::WrapRadians(match.Stood(match.monster).yaw - *sim::YawTo(match.Feet(), centre)) / kDegree; };
        if (std::abs(aside()) > 20.0F) ++turned;
        bool faced = false;
        float left = 0.0F, right = 0.0F;
        for (std::uint64_t step = 0; match.Does() == "look" && step < Ticks(2.0 * kLongest); ++step) {
            match.Run(1);
            if (match.Does() != "look") break;
            faced = faced || std::abs(aside()) < 1.5F;
            if (!faced) continue;
            left = std::min(left, aside());
            right = std::max(right, aside());
        }
        CHECK_MESSAGE(faced, "[mb-middle]");
        CHECK_MESSAGE((left < -68.0F && left > -72.0F && right > 68.0F && right < 72.0F), "[mb-middle] " << left << " " << right);
    }
    CHECK_MESSAGE(turned >= 1, "[mb-middle] it did not always come from there: " << turned);
    // In the middle there is no way to it: as it stands.
    PlacesMatch there(Puppet(701, {3.0F, 0.0F, 10.0F}), Searcher(Ring(5.0F, 9.0F, 3.0F, 16.0F), kLookFirst));
    there.Tell(there.Feet() + Math::Vec3{0.1F, 0.0F, 0.0F});
    REQUIRE(there.Until([&] { return there.Does() == "look"; }, 0.3));
    CHECK_MESSAGE(std::abs(there.Patrol().pick->restYaw) < 0.01F, "[mb-middle] " << there.Patrol().pick->restYaw);
}

TEST_CASE("world: places: the same steps pick the same places") {
    const auto play = [] {
        PlacesMatch match(Puppet(701, {4.0F, 0.0F, 4.0F}), Searcher(Ring(2.0F, 6.0F, 2.0F, 12.0F), kGoFirst));
        match.Tell(Math::Vec3{10.0F, 0.0F, 10.0F});
        return match.Picks(30.0);
    };
    const auto first = play();
    REQUIRE_MESSAGE(first.size() > 4U, "[mb-same] " << first.size());
    CHECK_MESSAGE(first == play(), "[mb-same]");
}
