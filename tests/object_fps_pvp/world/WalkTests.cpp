// How a body walks, whoever steers it (monster-brain declaration 3; judged by 10.1 B2 to B5): the step up, what it does
// not climb, the low ceilings beside a step, and what a kind that does not say how it crouches or jumps does. Of the
// players' own walk, here are the steps; the rest is WorldTests.cpp's.
#include <doctest/doctest.h>

#include "PortalRoomSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/WalkBody.hpp"

#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/physics_3d/Shapes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace P = GYO::Engine::Physics3d;
namespace sim = object_fps_pvp::sim;

constexpr float kHalfTurn = std::numbers::pi_v<float>;

// The players' kind, then: a monster's size that walks up a step of half a metre; a thin tall one that does; the first
// without a step height; the second, which crouches and does not jump.
constexpr PW::CharacterKindId kWide{1}, kThin{2}, kFlat{3}, kLow{4};

std::string KindText(const std::string& body, const std::string& movement) {
    return CharacterHead() + R"("body": )" + body + R"(, "movement": )" + movement +
           R"(, "health": {"maximum_hp": 10, "parts": [{"name": "body", "permille": 1000}]}, "remains_seconds": 1, "blocks": {"body": [1, 1, 1]}})";
}
constexpr const char* kWideBody = R"({"height": 1.5, "radius": 0.5, "eye_height": 1.1})";
constexpr const char* kThinBody = R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1})";
const std::string kHits = HitboxHead() + R"("shapes": [{"part": "body", "kind": "box", "offset": [0, 0.7, 0], "half": [0.2, 0.7, 0.2]}]})";

std::shared_ptr<const PW::GameContent> Walkers() {
    static const std::shared_ptr<const PW::GameContent> content = [] {
        const ContentFolder folder;
        const std::string steps = R"({"mode": "walk", "movement_speed": 2.5, "step_height": 0.5, "turn_degrees_per_second": 240})";
        folder.Kind("wide", KindText(kWideBody, steps), kHits);
        folder.Kind("thin", KindText(kThinBody, steps), kHits);
        folder.Kind("flat", KindText(kWideBody, R"({"mode": "walk", "movement_speed": 2.5, "turn_degrees_per_second": 240})"), kHits);
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["post.json"]})");
        folder.BareArena();
        folder.Kind("post", CharacterHead() + R"("body": {"height": 1, "radius": 0.3, "eye_height": 0.9},
            "health": {"maximum_hp": 10, "parts": [{"name": "body", "permille": 1000}]}, "remains_seconds": 1, "blocks": {"body": [1, 1, 1]}})", kHits);
        folder.Kind("low", KindText(kThinBody, R"({"mode": "walk", "movement_speed": 2.5, "crouch_speed_scale": 0.5, "turn_degrees_per_second": 240})"), kHits);
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "wide", "thin", "flat", "low", "post"]})");
        folder.Write("spawns/post.json", R"({"version": 3, "id": "post", "character": "post"})");
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        return std::make_shared<const PW::GameContent>(std::move(*loaded));
    }();
    return content;
}

// The same on an arena without a floor plane: its map is the ground.
std::shared_ptr<const PW::GameContent> WalkersOnTheMap() {
    auto content = std::make_shared<PW::GameContent>(*Walkers());
    content->arenas.front().floor.reset();
    return content;
}

// Seven lanes side by side along +Z over the arena's floor (20 m x 20 m), a body in each: bodies do not hold each other.
constexpr std::size_t kLanes = 7;
constexpr float kLaneWidth = 2.5F;
constexpr float kFrom = 6.0F;
// Where the step's edge is.
constexpr float kEdge = 8.0F;
float LaneX(const std::size_t lane) { return 1.5F + kLaneWidth * static_cast<float>(lane); }
// A box across a lane.
Math::Aabb Across(const std::size_t lane, const float bottom, const float top, const float from, const float to) {
    const float half = 0.5F * kLaneWidth;
    return {{std::max(LaneX(lane) - half, 0.0F), bottom, from}, {LaneX(lane) + half, top, to}};
}

struct WalkMatch : PlayedMatch {
    P::BoxSet walls;
    explicit WalkMatch(const std::vector<Math::Aabb>& boxes, std::shared_ptr<const PW::GameContent> content = Walkers())
        : PlayedMatch(std::move(content), 0), walls(Built(boxes)) {
        World().Insert(PW::kArenaEntity, P::Collider{P::Shape{walls}});
    }
    static P::BoxSet Built(const std::vector<Math::Aabb>& boxes) {
        auto built = P::BoxSet::Build(boxes);
        REQUIRE(static_cast<bool>(built));
        return std::move(*built);
    }
    K::EntityId Add(const PW::CharacterKindId kind, const Math::Vec3 feet) {
        const K::EntityId id = AddPlayer(feet);
        *World().GetMut<PW::CharacterKindId>(id) = kind;
        World().GetMut<PW::PlayerCombat>(id)->hp = PW::KindOf(*World().Resource<PW::GameRules>(), kind).stats.maximumHp;
        return id;
    }
    void Walk(const K::EntityId id, const float yaw = 0.0F) {
        PW::PlayerInput input{.yaw = yaw, .present = 1};
        input.forward = 1.0F;
        Steer(id, input);
    }
    // Whether the body is in no wall.
    bool Free(const K::EntityId id) {
        const sim::BodySize& size = PW::KindOf(*World().Resource<PW::GameRules>(), *World().Get<PW::CharacterKindId>(id)).bodySize;
        const PW::WalkShape shape{sim::BodyHeight(size, Body(id).crouched != 0), size.radius};
        const auto found = P::FindBoxContacts(PW::ShapeOf(shape), PW::PoseAt(Body(id).feet, shape), walls, P::Pose{}, 0.0F);
        REQUIRE(static_cast<bool>(found));
        return std::none_of(found->begin(), found->end(), [](const P::BoxContact& contact) { return contact.contact.distance < -0.001F; });
    }
};

// What a walk went through, step by step.
struct Course {
    bool free = true;
    // The most steps in a row it stood on nothing.
    int hung = 0;
    float highest = 0.0F;
    void Note(WalkMatch& match, const K::EntityId id) {
        const PW::PlayerBody& body = match.Body(id);
        free = free && match.Free(id);
        hanging = body.grounded != 0 ? 0 : hanging + 1;
        hung = std::max(hung, hanging);
        highest = std::max(highest, body.feet.y);
    }

private:
    int hanging = 0;
};
std::vector<Course> Go(WalkMatch& match, const std::vector<K::EntityId>& bodies, const float yaw, const int steps) {
    std::vector<Course> courses(bodies.size());
    for (const K::EntityId id : bodies) match.Walk(id, yaw);
    for (int step = 0; step < steps; ++step) {
        match.Run(1);
        for (std::size_t i = 0; i < bodies.size(); ++i) courses[i].Note(match, bodies[i]);
    }
    return courses;
}

// The feet rest on a wall's top a skin (0.01) above it.
constexpr float kRest = 0.01F;
} // namespace

TEST_CASE("world: walk: a body walks up a step as high as its step height and no higher, straight and askew") {
    // The first is lower than the round foot slides up by itself.
    const std::vector<float> heights{0.25F, 0.4375F, 0.5F, 0.5625F, 0.625F, 0.75F, 1.0F};
    REQUIRE(heights.size() == kLanes);
    std::vector<Math::Aabb> boxes;
    for (std::size_t lane = 0; lane < kLanes; ++lane) boxes.push_back(Across(lane, -1.0F, heights[lane], kEdge, 20.0F));
    for (const PW::CharacterKindId kind : {kWide, kThin}) {
        for (const float yaw : {0.0F, 0.3F, -0.3F}) {
            WalkMatch match(boxes);
            std::vector<K::EntityId> bodies;
            for (std::size_t lane = 0; lane < kLanes; ++lane) bodies.push_back(match.Add(kind, {LaneX(lane) - (kEdge - kFrom) * std::tan(yaw), 0.0F, kFrom}));
            // Long enough to try a step that is too high again and again.
            const std::vector<Course> courses = Go(match, bodies, yaw, 64 * 2);
            const float radius = PW::KindOf(*match.World().Resource<PW::GameRules>(), kind).bodySize.radius;
            for (std::size_t lane = 0; lane < kLanes; ++lane) {
                CAPTURE(heights[lane]);
                CAPTURE(yaw);
                CAPTURE(radius);
                const PW::PlayerBody& body = match.Body(bodies[lane]);
                CHECK_MESSAGE(courses[lane].free, "[mm-step-free]");
                CHECK_MESSAGE(body.grounded == 1, "[mm-step-stands]");
                if (heights[lane] <= 0.5F) {
                    CHECK_MESSAGE(body.feet.y == doctest::Approx(heights[lane] + kRest).epsilon(0.002), "[mm-step-up] " << body.feet.y);
                    CHECK_MESSAGE(body.feet.z > kEdge + 1.0F, "[mm-step-up] goes on: " << body.feet.z);
                } else {
                    CHECK_MESSAGE(courses[lane].highest < 0.02F, "[mm-step-too-high] " << courses[lane].highest);
                    CHECK_MESSAGE(body.feet.z < kEdge - radius, "[mm-step-too-high] " << body.feet.z);
                }
            }
        }
    }
}

TEST_CASE("world: walk: on the way up a step the body stands, however slowly it goes") {
    WalkMatch match({{{0.0F, -1.0F, kEdge}, {20.0F, 0.5F, 20.0F}}});
    const K::EntityId quick = match.Add(kWide, {3, 0, kFrom});
    const K::EntityId slow = match.Add(kWide, {8, 0, kEdge - 0.6F});
    match.Walk(quick);
    PW::PlayerInput creeping{.present = 1};
    creeping.forward = 0.1F;
    match.Steer(slow, creeping);
    Course up;
    Course crept;
    float farthest = 0.0F;
    for (int step = 0; step < 64 * 5; ++step) {
        const float before = match.Body(quick).feet.z;
        match.Run(1);
        if (step < 64 * 2) {
            up.Note(match, quick);
            farthest = std::max(farthest, match.Body(quick).feet.z - before);
        }
        crept.Note(match, slow);
    }
    CHECK_MESSAGE(up.hung == 0, "[mm-step-leans] " << up.hung);
    CHECK_MESSAGE(farthest <= 2.5F / 64.0F + 0.001F, "[mm-step-pace] " << farthest);
    CHECK_MESSAGE(crept.hung == 0, "[mm-step-leans] slowly: " << crept.hung);
    CHECK_MESSAGE(match.Body(slow).feet.y == doctest::Approx(0.5F + kRest).epsilon(0.002), "[mm-step-slow] " << match.Body(slow).feet.y);
}

TEST_CASE("world: walk: a body in the air stands on no steep edge and no wall's side, and steps up from the ground only") {
    // Each falls beside a box: from 2 mm off the edge of a high one, which faces up by a third there (nearer than a slide
    // leaves it, so the ground probe meets the edge), down a wall it is pushed against, and against a step it could walk up.
    struct Falling {
        std::string what;
        PW::CharacterKindId kind;
        float top, from, gap, forward;
    };
    for (const Falling& falling : {Falling{"[mm-fall-edge]", kFlat, 1.0F, 0.6764F, 0.47F, 0.0F}, Falling{"[mm-fall-wall]", kThin, 5.0F, 1.0F, 0.26F, 1.0F},
                                   Falling{"[mm-fall-step]", kThin, 0.5F, 0.24F, 0.26F, 1.0F}}) {
        WalkMatch match({{{0.0F, -1.0F, kEdge}, {20.0F, falling.top, 20.0F}}});
        const K::EntityId id = match.Add(falling.kind, {5.0F, falling.from, kEdge - falling.gap});
        PW::PlayerInput input{.present = 1};
        input.forward = falling.forward;
        match.Steer(id, input);
        int steps = 0;
        // Off an edge it slides slowly: its fall begins again at every step the edge holds it up.
        while (match.Body(id).feet.y > 0.0F && steps < 64 * 4) {
            const float before = match.Body(id).feet.y;
            match.Run(1);
            ++steps;
            const PW::PlayerBody& body = match.Body(id);
            // No higher than being pushed off to the skin takes it.
            REQUIRE_MESSAGE(body.feet.y < before + kRest, falling.what << " lifted: " << before << " to " << body.feet.y);
            CHECK_MESSAGE((body.grounded == 0 || body.feet.y < 0.05F), falling.what << " it stands at " << body.feet.y);
        }
        CHECK_MESSAGE(match.Body(id).feet.y == 0.0F, falling.what << " " << match.Body(id).feet.y);
    }
}

TEST_CASE("world: walk: a wall beside a slow body does not quicken it, on the flat or over an edge") {
    // Askew along a wall it is held back a little at every step, as it is by a riser; here is no step to walk up.
    constexpr float kTop = 1.5F;
    constexpr float kSlow = 0.1F;
    enum class Ground { Plane, Map, Ledge };
    for (const Ground ground : {Ground::Plane, Ground::Map, Ground::Ledge}) {
        const bool ledge = ground == Ground::Ledge;
        CAPTURE(static_cast<int>(ground));
        std::vector<Math::Aabb> boxes{{{10.0F, -1.0F, 0.0F}, {11.0F, 5.0F, 20.0F}}};
        if (ledge) boxes.push_back({{0.0F, -1.0F, 0.0F}, {10.0F, kTop, kEdge}});
        if (ground == Ground::Map) boxes.push_back({{0.0F, -1.0F, 0.0F}, {10.0F, 0.0F, 20.0F}});
        WalkMatch match(boxes, ground == Ground::Map ? WalkersOnTheMap() : Walkers());
        // Over the edge it goes on from the ledge to the floor plane.
        const K::EntityId id = match.Add(kWide, {9.4F, ledge ? kTop + kRest : ground == Ground::Map ? kRest : 0.0F, kEdge - 0.3F});
        PW::PlayerInput input{.yaw = 0.5F, .present = 1};
        input.forward = kSlow;
        match.Steer(id, input);
        float farthest = 0.0F;
        float deepest = 0.0F;
        for (int step = 0; step < 64 * 5; ++step) {
            const Math::Vec3 before = match.Body(id).feet;
            match.Run(1);
            const Math::Vec3 after = match.Body(id).feet;
            // On the ledge's edge the round foot slides off faster than it walks.
            if (!ledge) farthest = std::max(farthest, after.z - before.z);
            deepest = std::max(deepest, before.y - after.y);
        }
        CHECK_MESSAGE(farthest <= kSlow * 2.5F / 64.0F + 0.0005F, "[mm-walk-pace] in a step: " << farthest);
        // What a fall of 1.5 m is at its end, in a step.
        CHECK_MESSAGE(deepest < 0.13F, "[mm-walk-no-drop] in a step: " << deepest);
        if (ledge) CHECK_MESSAGE(match.Body(id).feet.y == 0.0F, "[mm-walk-no-drop] it went over: " << match.Body(id).feet.y);
    }
}

TEST_CASE("world: walk: a body whose step ends just at an edge does not hop on it") {
    WalkMatch match({{{0.0F, -1.0F, kEdge}, {20.0F, 0.25F, 20.0F}}});
    std::vector<K::EntityId> bodies;
    for (int i = 1; i <= 4; ++i) {
        // One step from where it is, its side is past the edge by a fraction of a millimetre.
        bodies.push_back(match.Add(kThin, {5.0F, 0.0F, kEdge - 0.25F - 2.5F / 64.0F + 0.00005F * static_cast<float>(i)}));
    }
    for (const Course& course : Go(match, bodies, 0.0F, 64)) CHECK_MESSAGE(course.hung == 0, "[mm-step-graze] " << course.hung);
    for (const K::EntityId id : bodies) {
        CHECK_MESSAGE(match.Body(id).feet.y == doctest::Approx(0.25F + kRest).epsilon(0.002), "[mm-step-graze] " << match.Body(id).feet.y);
    }
}

TEST_CASE("world: walk: a step is measured from the floor under the body, not from a ledge its side rests on") {
    // The floor is the arena's plane or, as in a map, a shape the body stands on: each is found in its own way.
    for (const bool ground : {false, true}) {
        CAPTURE(ground);
        // The ledge is narrower than the body's radius, and the top behind it higher than a step from the ground.
        std::vector<Math::Aabb> boxes{{{0.0F, -1.0F, kEdge}, {20.0F, 0.25F, kEdge + 0.2F}}, {{0.0F, -1.0F, kEdge + 0.2F}, {20.0F, 0.7F, 20.0F}}};
        if (ground) boxes.push_back({{0.0F, -1.0F, 0.0F}, {20.0F, 0.0F, kEdge}});
        WalkMatch match(boxes, ground ? WalkersOnTheMap() : Walkers());
        const K::EntityId id = match.Add(kThin, {5, ground ? kRest : 0.0F, kFrom});
        const std::vector<Course> course = Go(match, {id}, 0.0F, 64 * 3);
        CHECK(course[0].free);
        CHECK_MESSAGE(match.Body(id).feet.z < kEdge, "[mm-step-measured] " << match.Body(id).feet.z);
        CHECK_MESSAGE(course[0].highest < 0.27F, "[mm-step-measured] " << course[0].highest);
        CHECK_MESSAGE(match.Body(id).grounded == 1, "[mm-step-measured] it stands on the ledge");
    }
}

TEST_CASE("world: walk: stairs are walked up step after step, and down; a body falls from the last") {
    std::vector<Math::Aabb> stairs;
    for (int i = 0; i < 4; ++i) {
        const float from = kEdge + static_cast<float>(i);
        stairs.push_back({{0.0F, -1.0F, from}, {5.0F, 0.5F * static_cast<float>(i + 1), 14.0F}});
        // Beside them, half as high and half as deep.
        stairs.push_back({{5.0F, -1.0F, kEdge + 0.5F * static_cast<float>(i)}, {10.0F, 0.25F * static_cast<float>(i + 1), 14.0F}});
    }
    WalkMatch match(stairs);
    const std::vector<K::EntityId> bodies{match.Add(kWide, {2.5F, 0, kFrom}), match.Add(kWide, {7.5F, 0, kFrom})};
    const std::vector<Course> up = Go(match, bodies, 0.0F, 64 * 5 / 2);
    CHECK_MESSAGE(match.Body(bodies[0]).feet.y == doctest::Approx(2.0F + kRest).epsilon(0.001), "[mm-stairs] " << match.Body(bodies[0]).feet.y);
    CHECK_MESSAGE(match.Body(bodies[1]).feet.y == doctest::Approx(1.0F + kRest).epsilon(0.001), "[mm-stairs] " << match.Body(bodies[1]).feet.y);
    const std::vector<Course> down = Go(match, bodies, kHalfTurn, 64 * 3);
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        CAPTURE(i);
        CHECK_MESSAGE((up[i].free && down[i].free), "[mm-stairs] in no wall");
        CHECK_MESSAGE(match.Body(bodies[i]).feet.y == 0.0F, "[mm-stairs] down again: " << match.Body(bodies[i]).feet.y);
        CHECK_MESSAGE(match.Body(bodies[i]).grounded == 1, "[mm-stairs]");
    }
    // Off the far side of the top, 2 m down.
    const std::vector<Course> over = Go(match, {bodies[0]}, 0.0F, 64 * 5);
    CHECK_MESSAGE(over[0].hung > 20, "[mm-stairs] it falls: " << over[0].hung);
    CHECK_MESSAGE(match.Body(bodies[0]).feet.y == 0.0F, "[mm-stairs] and lands");
}

TEST_CASE("world: walk: stairs no deeper than the body's radius are walked up too, on a floor plane or on the map's ground") {
    // The maps' cells are half a metre: a slope of them, and stairs of a quarter. Held off the next riser by the skin, the
    // wide body's middle never comes over a tread's edge.
    for (const bool ground : {false, true}) {
        for (const float rise : {0.25F, 0.5F}) {
            std::vector<Math::Aabb> stairs;
            if (ground) stairs.push_back({{0.0F, -3.0F, 0.0F}, {20.0F, 0.0F, kEdge}});
            for (int i = 0; i < 4; ++i) {
                stairs.push_back({{0.0F, -3.0F, kEdge + rise * static_cast<float>(i)}, {20.0F, rise * static_cast<float>(i + 1), 20.0F}});
            }
            for (const float yaw : {0.0F, 0.3F, 0.6F}) {
                WalkMatch match(stairs, ground ? WalkersOnTheMap() : Walkers());
                const float feet = ground ? kRest : 0.0F;
                const std::vector<K::EntityId> bodies{match.Add(kWide, {3.0F, feet, kFrom}), match.Add(kThin, {3.0F, feet, kFrom})};
                const std::vector<Course> courses = Go(match, bodies, yaw, 200);
                for (std::size_t i = 0; i < bodies.size(); ++i) {
                    CAPTURE(ground);
                    CAPTURE(rise);
                    CAPTURE(yaw);
                    CAPTURE(i);
                    CHECK_MESSAGE(courses[i].free, "[mm-stairs-narrow] in no wall");
                    CHECK_MESSAGE(courses[i].hung == 0, "[mm-stairs-narrow] " << courses[i].hung);
                    CHECK_MESSAGE(match.Body(bodies[i]).feet.y == doctest::Approx(4.0F * rise + kRest).epsilon(0.001),
                                  "[mm-stairs-narrow] " << match.Body(bodies[i]).feet.y);
                }
            }
        }
    }
}

TEST_CASE("world: walk: a step height gives nothing along a wall, and without one the foot only slides up what is lower than its radius") {
    // A wall along the way at the first lane, steps of 0.25 m and of the body's radius at others.
    WalkMatch match({{{2.0F, -1.0F, 0.0F}, {2.5F, 3.0F, 20.0F}}, Across(2, -1.0F, 0.25F, kEdge, 20.0F), Across(4, -1.0F, 0.5F, kEdge, 20.0F)});
    const K::EntityId steps = match.Add(kWide, {1.4F, 0, 3});
    const K::EntityId flat = match.Add(kFlat, {1.4F, 0, 3});
    for (const K::EntityId id : {steps, flat}) match.Walk(id, 0.5F);
    const K::EntityId low = match.Add(kFlat, {LaneX(2), 0, kFrom});
    const K::EntityId high = match.Add(kFlat, {LaneX(4), 0, kFrom});
    match.Walk(low);
    match.Walk(high);
    match.Run(64 * 2);
    CHECK_MESSAGE(match.Body(steps).feet.z == match.Body(flat).feet.z, "[mm-step-wall] " << match.Body(steps).feet.z);
    CHECK_MESSAGE(match.Body(steps).feet.y == 0.0F, "[mm-step-wall] " << match.Body(steps).feet.y);
    CHECK_MESSAGE(match.Body(low).feet.y == doctest::Approx(0.25F + kRest).epsilon(0.002), "[mm-step-none] " << match.Body(low).feet.y);
    CHECK_MESSAGE(match.Body(high).feet.y == 0.0F, "[mm-step-none] " << match.Body(high).feet.y);
    CHECK_MESSAGE(match.Body(high).feet.z < kEdge - 0.5F, "[mm-step-none] " << match.Body(high).feet.z);
}

TEST_CASE("world: walk: beside a low ceiling a body goes up a step where there is room for its height and the step, else it stops and can go back") {
    // How much more than the body's height is free over the lower side, from just enough to stand.
    const auto spare = [](const std::size_t lane) { return 0.0625F + 0.125F * static_cast<float>(lane); };
    for (const PW::CharacterKindId kind : {kWide, kThin}) {
        for (const float step : {0.25F, 0.5F}) {
            // Whether the ceiling is over the lower side alone, or goes on over the step.
            for (const bool over : {false, true}) {
                const float height = Walkers()->characters.kinds.at(kind.value).bodySize.height;
                std::vector<Math::Aabb> boxes;
                for (std::size_t lane = 0; lane < kLanes; ++lane) {
                    boxes.push_back(Across(lane, -1.0F, step, kEdge, 20.0F));
                    boxes.push_back(Across(lane, height + spare(lane), 6.0F, 0.0F, over ? 20.0F : kEdge));
                }
                WalkMatch match(boxes);
                std::vector<K::EntityId> bodies;
                for (std::size_t lane = 0; lane < kLanes; ++lane) bodies.push_back(match.Add(kind, {LaneX(lane), 0.0F, kFrom}));
                const std::vector<Course> there = Go(match, bodies, 0.0F, 64 * 2);
                std::vector<bool> passed;
                std::vector<bool> stood;
                for (const K::EntityId id : bodies) {
                    passed.push_back(match.Body(id).feet.z > kEdge + 0.5F);
                    stood.push_back(match.Body(id).grounded == 1);
                }
                const std::vector<Course> back = Go(match, bodies, kHalfTurn, 64 * 2);
                for (std::size_t lane = 0; lane < kLanes; ++lane) {
                    CAPTURE(kind.value);
                    CAPTURE(step);
                    CAPTURE(over);
                    CAPTURE(spare(lane));
                    // The table for the paths (monster-brain declaration 3.3).
                    CHECK_MESSAGE(passed[lane] == (spare(lane) > step), "[mm-ceiling-room]");
                    CHECK_MESSAGE((there[lane].free && back[lane].free), "[mm-ceiling-free]");
                    CHECK_MESSAGE(stood[lane], "[mm-ceiling-stands]");
                    CHECK_MESSAGE(there[lane].hung == 0, "[mm-ceiling-stands] " << there[lane].hung);
                    CHECK_MESSAGE(match.Body(bodies[lane]).feet.z < kEdge - 1.0F, "[mm-ceiling-back] " << match.Body(bodies[lane]).feet.z);
                    CHECK_MESSAGE(match.Body(bodies[lane]).feet.y == 0.0F, "[mm-ceiling-back] " << match.Body(bodies[lane]).feet.y);
                }
            }
        }
    }
}

TEST_CASE("world: walk: a body is not lifted into a beam over it, and so not through one") {
    // A narrow beam a little over the body's height, before a step: lifted into it, a body would be pushed out of its far side.
    const auto walks = [](const PW::CharacterKindId kind, const float height, const float from, const float to) {
        WalkMatch match({{{0.0F, -1.0F, kEdge}, {20.0F, 0.5F, 20.0F}}, {{0.0F, height + 0.1F, from}, {20.0F, height + 0.3F, to}}});
        const K::EntityId id = match.Add(kind, {5, 0, kFrom});
        const std::vector<Course> course = Go(match, {id}, 0.0F, 64 * 2);
        CHECK_MESSAGE(course[0].free, "[mm-ceiling-beam] in no wall");
        CHECK_MESSAGE(match.Body(id).feet.y == 0.0F, "[mm-ceiling-beam] " << match.Body(id).feet.y);
        CHECK_MESSAGE(match.Body(id).feet.z < kEdge, "[mm-ceiling-beam] " << match.Body(id).feet.z);
    };
    walks(kThin, 1.8F, 7.4F, 7.5F);
    walks(kWide, 1.5F, 7.3F, 7.4F);
}

// The players, who are to walk up a quarter of a metre: their step height is a little more, for what a height is off by.
// It is written here, whatever the shipped one is.
namespace {
constexpr float kQuarter = 0.25F;
// What a prop's stairs may be off by, and the next height of the maps' blocks over a quarter.
constexpr float kOffQuarter = 0.255F, kNextHeight = 0.28125F;
constexpr float kStepHeight = 0.26F;
// A foot that comes down stands as soon as it is within twice the rest of what it lands on.
constexpr float kHighestLanding = 2.1F * kRest;
std::shared_ptr<const PW::GameContent> SteppingPlayers(const float height = kStepHeight) {
    auto content = std::make_shared<PW::GameContent>(*Walkers());
    PlayerKindOf(*content).movementAbility->stepHeight = height;
    return content;
}
PW::PlayerInput Steering(const float yaw, const float forward, const float right, const bool crouches) {
    PW::PlayerInput input{.forward = forward, .right = right, .yaw = yaw, .present = 1};
    input.Hold(PW::kHoldCrouch, crouches);
    return input;
}
// Stairs a quarter deep, along +Z from edge on, 20 m wide to the right of left.
std::vector<Math::Aabb> QuarterStairs(const int count, const float rise = kQuarter, const float left = 0.0F, const float edge = kEdge) {
    std::vector<Math::Aabb> stairs;
    for (int i = 0; i < count; ++i) {
        stairs.push_back({{left, -1.0F, edge + kQuarter * static_cast<float>(i)}, {left + 20.0F, rise * static_cast<float>(i + 1), edge + 12.0F}});
    }
    return stairs;
}
} // namespace

TEST_CASE("world: walk: the players walk up a quarter of a metre, standing, crouched and askew; half a metre they jump") {
    std::vector<Math::Aabb> boxes;
    const std::vector<float> heights{kQuarter, kOffQuarter, kNextHeight, 0.5F};
    for (std::size_t lane = 0; lane < heights.size(); ++lane) boxes.push_back(Across(lane, -1.0F, heights[lane], kEdge, 20.0F));
    // Straight, askew by the view, and askew by the keys.
    struct Way {
        float yaw, right;
    };
    for (const Way way : {Way{0.0F, 0.0F}, Way{0.3F, 0.0F}, Way{-0.3F, 0.0F}, Way{-0.5F, 1.0F}}) {
        for (const bool crouches : {false, true}) {
            CAPTURE(way.yaw);
            CAPTURE(way.right);
            CAPTURE(crouches);
            WalkMatch match(boxes, SteppingPlayers());
            std::vector<K::EntityId> players;
            for (std::size_t lane = 0; lane < heights.size(); ++lane) {
                players.push_back(match.AddPlayer({LaneX(lane), 0.0F, kEdge - 0.5F}));
                match.Steer(players.back(), Steering(way.yaw, 1.0F, way.right, crouches));
            }
            std::vector<Course> courses(players.size());
            // A metre and a bit: within its lane.
            for (int step = 0; step < (crouches ? 40 : 17); ++step) {
                match.Run(1);
                for (std::size_t lane = 0; lane < players.size(); ++lane) courses[lane].Note(match, players[lane]);
            }
            for (std::size_t lane = 0; lane < players.size(); ++lane) {
                CAPTURE(heights[lane]);
                const PW::PlayerBody& body = match.Body(players[lane]);
                CHECK_MESSAGE((body.crouched != 0) == crouches, "the premise");
                CHECK_MESSAGE((courses[lane].free && courses[lane].hung == 0), "[ps-step-stands]");
                if (lane < 2) {
                    CHECK_MESSAGE(body.feet.y == doctest::Approx(heights[lane] + kRest).epsilon(0.002), "[ps-step-up] " << body.feet.y);
                    CHECK_MESSAGE(body.feet.z > kEdge, "[ps-step-up] " << body.feet.z);
                } else {
                    CHECK_MESSAGE(courses[lane].highest < 0.02F, "[ps-step-too-high] " << courses[lane].highest);
                }
            }
            if (crouches) continue;
            PW::PlayerInput jump = Steering(way.yaw, 1.0F, way.right, false);
            jump.Press(PW::kPressJump, true);
            match.Steer(players.back(), jump);
            match.Run(1);
            match.Steer(players.back(), Steering(way.yaw, 1.0F, way.right, false));
            match.Run(28);
            const PW::PlayerBody& landed = match.Body(players.back());
            CHECK_MESSAGE(landed.grounded == 1, "[ps-step-jump] it stands");
            CHECK_MESSAGE((landed.feet.y > 0.5F && landed.feet.y < 0.5F + kHighestLanding), "[ps-step-jump] " << landed.feet.y);
        }
    }
}

TEST_CASE("world: walk: the players walk up stairs of a quarter to the top, and down again unhurt") {
    // Higher than a fall that does no harm (damage_rules.json's safe_height): a body that left the stairs at the top would
    // be hurt. Going down it is off the ground for some of the way: nothing holds a walking body to a lower step.
    constexpr int kStairs = 20;
    for (const float yaw : {0.0F, 0.6F}) {
        for (const bool crouches : {false, true}) {
            CAPTURE(yaw);
            CAPTURE(crouches);
            WalkMatch match(QuarterStairs(kStairs), SteppingPlayers());
            const K::EntityId player = match.AddPlayer({5.0F, 0.0F, kFrom});
            const std::uint32_t hp = match.Combat(player).hp;
            REQUIRE(kQuarter * kStairs > match.World().Resource<PW::GameRules>()->tables.damage.fall.value().safeHeight);
            Course up;
            match.Steer(player, Steering(yaw, 1.0F, 0.0F, crouches));
            for (int step = 0; step < (crouches ? 384 : 176); ++step) {
                match.Run(1);
                up.Note(match, player);
            }
            CHECK_MESSAGE((up.free && up.hung == 0), "[ps-stairs-up] " << up.hung);
            CHECK_MESSAGE(match.Body(player).feet.y == doctest::Approx(kQuarter * kStairs + kRest).epsilon(0.001), "[ps-stairs-up] " << match.Body(player).feet.y);
            Course down;
            match.Steer(player, Steering(yaw + kHalfTurn, 1.0F, 0.0F, crouches));
            for (int step = 0; step < (crouches ? 384 : 176); ++step) {
                match.Run(1);
                down.Note(match, player);
            }
            CHECK_MESSAGE(down.free, "[ps-stairs-down] in no wall");
            CHECK_MESSAGE((match.Body(player).feet.y == 0.0F && match.Body(player).grounded == 1), "[ps-stairs-down] " << match.Body(player).feet.y);
            CHECK_MESSAGE(match.Combat(player).hp == hp, "[ps-stairs-down] unhurt");
        }
    }
}

TEST_CASE("world: walk: far from the origin too the players walk up stairs of a quarter, and of a little more") {
    for (const float away : {500.0F, 1000.0F}) {
        for (const float rise : {kQuarter, kOffQuarter}) {
            for (const float yaw : {0.0F, 0.6F}) {
                CAPTURE(away);
                CAPTURE(rise);
                CAPTURE(yaw);
                auto content = std::make_shared<PW::GameContent>(*SteppingPlayers());
                content->arenas.front().width = content->arenas.front().depth = 1100.0F;
                WalkMatch match(QuarterStairs(8, rise, away, away), content);
                // Not at a place a float has to the last bit.
                const K::EntityId player = match.AddPlayer({away + 5.1F, 0.0F, away - 0.7F});
                match.Steer(player, Steering(yaw, 1.0F, 0.0F, false));
                Course up;
                for (int step = 0; step < 64; ++step) {
                    match.Run(1);
                    up.Note(match, player);
                }
                CHECK_MESSAGE((up.free && up.hung == 0), "[ps-stairs-far] " << up.hung);
                CHECK_MESSAGE(match.Body(player).feet.y == doctest::Approx(8.0F * rise + kRest).epsilon(0.001), "[ps-stairs-far] " << match.Body(player).feet.y);
            }
        }
    }
}

TEST_CASE("world: walk: the shipped players walk up a quarter of a metre, and not the next height of the maps' blocks") {
    const std::vector<float> heights{kQuarter, kOffQuarter, kNextHeight};
    std::vector<Math::Aabb> boxes;
    for (std::size_t lane = 0; lane < heights.size(); ++lane) boxes.push_back(Across(lane, -1.0F, heights[lane], kEdge, 20.0F));
    WalkMatch match(boxes, SteppingPlayers(ContentAsShipped()->characters.Player().movementAbility.value().stepHeight));
    std::vector<K::EntityId> players;
    for (std::size_t lane = 0; lane < heights.size(); ++lane) {
        players.push_back(match.AddPlayer({LaneX(lane), 0.0F, kEdge - 0.5F}));
        match.Steer(players.back(), Steering(0.0F, 1.0F, 0.0F, false));
    }
    match.Run(40);
    for (std::size_t lane = 0; lane < heights.size(); ++lane) {
        const Math::Vec3& feet = match.Body(players[lane]).feet;
        const bool climbs = heights[lane] < kNextHeight;
        CHECK_MESSAGE((feet.z > kEdge) == climbs, "[ps-shipped] " << heights[lane] << ": z " << feet.z);
        CHECK_MESSAGE((feet.y > heights[lane]) == climbs, "[ps-shipped] " << heights[lane] << ": y " << feet.y);
    }
}

TEST_CASE("world: walk: the players do not walk up where their head has no room; crouched they do") {
    // Over the lower side there is room for the body and less than the step; over the other lane, for more.
    std::vector<Math::Aabb> boxes;
    for (const std::size_t lane : {0U, 1U}) {
        boxes.push_back(Across(lane, -1.0F, kQuarter, kEdge, 20.0F));
        boxes.push_back(Across(lane, 1.8F + (lane == 0 ? 0.125F : 0.3125F), 6.0F, 0.0F, 20.0F));
    }
    for (const bool crouches : {false, true}) {
        WalkMatch match(boxes, SteppingPlayers());
        const std::vector<K::EntityId> players{match.AddPlayer({LaneX(0), 0.0F, kFrom}), match.AddPlayer({LaneX(1), 0.0F, kFrom})};
        for (const K::EntityId player : players) match.Steer(player, Steering(0.0F, 1.0F, 0.0F, crouches));
        match.Run(64 * 2);
        for (std::size_t lane = 0; lane < players.size(); ++lane) {
            CAPTURE(lane);
            CAPTURE(crouches);
            CHECK_MESSAGE(match.Free(players[lane]), "[ps-ceiling]");
            CHECK_MESSAGE((match.Body(players[lane]).feet.z > kEdge + 0.5F) == (lane == 1 || crouches), "[ps-ceiling] " << match.Body(players[lane]).feet.z);
        }
    }
}

TEST_CASE("world: walk: on stairs a Client's player is at every step where the Match's then is") {
    constexpr int kStairs = 12;
    const auto content = SteppingPlayers();
    Session session(1, 1, 0, content, {}, 60, std::nullopt, content);
    session.Frames(90);
    const P::BoxSet walls = WalkMatch::Built(QuarterStairs(kStairs));
    for (K::World* world : {&session.Match(), &session.Client(0)}) world->Insert(PW::kArenaEntity, P::Collider{P::Shape{walls}});
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0);
    session.Match().GetMut<PW::PlayerBody>(player)->feet = {5.0F, 0.0F, kFrom};
    session.Frames(30, {Steering(0.0F, 0.0F, 0.0F, false)});
    REQUIRE(session.Client(0).Get<PW::PlayerBody>(player)->feet.z == kFrom);

    // What the Client made of it at a tick, when it first played it.
    std::map<std::uint64_t, PW::PlayerBody> predicted;
    int compared = 0;
    float highest = 0.0F;
    for (int frame = 0; frame < 64 * 5; ++frame) {
        session.Frame({Steering(frame < 64 * 2 ? 0.0F : kHalfTurn, 1.0F, 0.0F, false)});
        predicted.emplace(TickOf(session.Client(0)), *session.Client(0).Get<PW::PlayerBody>(player));
        const auto said = predicted.find(TickOf(session.Match()));
        if (said == predicted.end()) continue;
        ++compared;
        const PW::PlayerBody& is = *session.Match().Get<PW::PlayerBody>(player);
        const PW::PlayerBody& was = said->second;
        highest = std::max(highest, is.feet.y);
        CHECK_MESSAGE(was == is, "[ps-predicted] at " << said->first << ": " << was.feet.y << ", " << was.feet.z << " and " << is.feet.y << ", " << is.feet.z);
    }
    CHECK_MESSAGE(compared > 64 * 4, "the premise: " << compared);
    CHECK_MESSAGE(highest >= kQuarter * kStairs, "the premise: it went up: " << highest);
}

TEST_CASE("world: walk: a kind that crouches and does not jump stays crouched when it is told to jump") {
    WalkMatch match({{{0.0F, -1.0F, 18.0F}, {20.0F, 3.0F, 20.0F}}});
    const K::EntityId id = match.Add(kLow, {5, 0, 5});
    PW::PlayerInput input{.present = 1};
    input.Hold(PW::kHoldCrouch, true);
    match.Steer(id, input);
    match.Run(1);
    CHECK(match.Body(id).crouched == 1);
    input.Press(PW::kPressJump, true);
    match.Steer(id, input);
    for (int step = 0; step < 4; ++step) {
        match.Run(1);
        CHECK_MESSAGE(match.Body(id).crouched == 1, "[mm-crouch-kept]");
        CHECK(match.Body(id).feet.y == 0.0F);
    }
}

TEST_CASE("world: walk: a kind whose file says neither a crouch nor a jump does neither") {
    WalkMatch match({{{0.0F, -1.0F, 18.0F}, {20.0F, 3.0F, 20.0F}}});
    // The thin body has a crouched height, so that a crouch would show.
    const K::EntityId id = match.Add(kThin, {5, 0, 5});
    PW::PlayerInput input{.present = 1};
    input.Hold(PW::kHoldCrouch, true);
    match.Steer(id, input);
    match.Run(4);
    CHECK_MESSAGE(match.Body(id).crouched == 0, "[mm-no-crouch]");
    match.Press(id, PW::kPressJump);
    for (int step = 0; step < 16; ++step) {
        match.Run(1);
        CHECK_MESSAGE(match.Body(id).feet.y == 0.0F, "[mm-no-jump] " << match.Body(id).feet.y);
        CHECK_MESSAGE(match.Body(id).grounded == 1, "[mm-no-jump] stands");
    }
}

// Out of a portal's room onto the arena, whose floor is as high: a player who falls through the doorway, and the step it
// comes through in. The room's floor is a collider, the arena's a plane, so the feet come out the physics' skin above it.
namespace {
struct FallsOut final {
    PlayedMatch match{FurnishedWith(ShellAndRoom()), 0, BareArena()};
    K::EntityId id = match.AddPlayer({5.0F, 0.0F, 15.0F});
    static constexpr std::uint32_t kPlentyHp = 90'000;

    // Falls from `up` over the room's floor at `falling` m/s, `away` from the doorway and walking at it (none: on the spot).
    // (Lower than 0.3 m: its head is under the lintel.)
    void Fall(const float up, const float falling, const float away, const float forward) {
        PW::PlayerBody body;
        body.feet = {400.0F, up, -away};
        body.verticalVelocity = -falling;
        *match.World().GetMut<PW::PlayerBody>(id) = body;
        match.World().GetMut<PW::PlayerCombat>(id)->hp = kPlentyHp;
        match.Steer(id, PW::PlayerInput{.forward = forward, .present = 1});
    }
    // The body after the step it went through the doorway in, if the floor stopped its fall in that very step.
    std::optional<PW::PlayerBody> LandsAsItGoesThrough() {
        for (int step = 0; step < 30; ++step) {
            const PW::PlayerBody before = match.Body(id);
            match.Run(1);
            const PW::PlayerBody& now = match.Body(id);
            if (now.crossings == 0) continue;
            return before.verticalVelocity < 0.0F && now.verticalVelocity == 0.0F ? std::optional<PW::PlayerBody>(now) : std::nullopt;
        }
        return std::nullopt;
    }
    std::uint32_t Lost() { return kPlentyHp - match.Combat(id).hp; }
};
} // namespace

TEST_CASE("world: walk: a body that lands in the step it goes through a doorway stands on the other side at once") {
    FallsOut falls;
    int landed = 0;
    for (int i = 0; i < 40; ++i) {
        falls.Fall(0.2F, 4.0F, 0.01F + 0.01F * static_cast<float>(i), 1.0F);
        const std::optional<PW::PlayerBody> body = falls.LandsAsItGoesThrough();
        if (!body) continue;
        ++landed;
        CHECK_MESSAGE(body->grounded == 1, "[mm-door-lands] it stands");
        CHECK_MESSAGE(body->feet.y == 0.0F, "[mm-door-lands] on the floor: " << body->feet.y);
        falls.match.Run(1);
        CHECK_MESSAGE((falls.match.Body(falls.id).grounded == 1 && falls.match.Body(falls.id).feet.y == 0.0F), "[mm-door-lands] and goes on standing");
    }
    CHECK_MESSAGE(landed >= 2, "the premise: some of them land in that step: " << landed);
}

TEST_CASE("world: walk: a player that landed in a portal's room walks out of it onto the arena's floor without a fall") {
    FallsOut falls;
    float highest = 0.0F;
    for (int i = 0; i < 40; ++i) {
        falls.Fall(0.1F + 0.004F * static_cast<float>(i), 0.0F, 1.0F, 0.0F);
        // (A body is made standing.)
        falls.match.World().GetMut<PW::PlayerBody>(falls.id)->grounded = 0;
        falls.match.Run(40);
        REQUIRE_MESSAGE(falls.match.Body(falls.id).grounded == 1, "the premise: it has landed");
        highest = std::max(highest, falls.match.Body(falls.id).feet.y);
        falls.match.Steer(falls.id, PW::PlayerInput{.forward = 1.0F, .present = 1});
        int off = 0;
        for (int step = 0; step < 48; ++step) {
            falls.match.Run(1);
            off += falls.match.Body(falls.id).grounded == 0 ? 1 : 0;
        }
        REQUIRE_MESSAGE(falls.match.Body(falls.id).crossings == 1, "the premise: it went through");
        CHECK_MESSAGE(off == 0, "[ps-step-door] off the ground for " << off << " steps");
    }
    CHECK_MESSAGE(highest > 1.5F * kRest, "the premise: some of them stand higher than a walk leaves them: " << highest);
}

TEST_CASE("world: walk: a landing that hurts takes as much in the step a body goes through a doorway as anywhere") {
    FallsOut falls;
    falls.Fall(0.2F, 14.0F, 4.0F, 0.0F);
    falls.match.Run(30);
    const std::uint32_t anywhere = falls.Lost();
    REQUIRE_MESSAGE(anywhere > 0, "the premise: the fall hurts");
    int landed = 0;
    for (int i = 0; i < 40; ++i) {
        falls.Fall(0.2F, 14.0F, 0.004F + 0.004F * static_cast<float>(i), 1.0F);
        if (!falls.LandsAsItGoesThrough()) continue;
        ++landed;
        falls.match.Run(10);
        CHECK_MESSAGE(falls.Lost() == anywhere, "[mm-door-landing-hurts] " << falls.Lost() << " of " << anywhere);
    }
    CHECK_MESSAGE(landed >= 2, "the premise: some of them land in that step: " << landed);
}
