// Portals in the game (world/PortalRooms.hpp, world/PortalScene.hpp; portal declaration 5.5), from outside: a player walks
// into a box on the map and stands in a larger room elsewhere, and back; both ends have the same bits; a shot goes
// through once; what is dropped and who dies at the doorway stays on its side; and what a scene file may not say of them.
// The scenes are the tests' own, on the bare arena; the room is 400 m away.
#include <doctest/doctest.h>

#include "ItemTestSupport.hpp"
#include "PortalRoomSupport.hpp"

#include "object_fps_pvp/world/Search.hpp"

#include "engine/math/scalar/Angle.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
// Into the shell of ShellSaid, whose doorway faces +Z.
constexpr float kIn = kPi;

PW::PlayerInput Look(const float yaw, const float forward = 0.0F, const float right = 0.0F) {
    return PW::PlayerInput{.forward = forward, .right = right, .yaw = yaw, .present = 1};
}
bool InRoom(const Math::Vec3& feet) { return feet.x > 300.0F; }

// A Match on the bare arena with a shell and its room.
struct PortalMatch : PlayedMatch {
    explicit PortalMatch(const std::string& objects = ShellAndRoom()) : PlayedMatch(FurnishedWith(objects), 0, BareArena()) {}
    explicit PortalMatch(std::shared_ptr<const PW::GameContent> content) : PlayedMatch(std::move(content), 0, BareArena()) {}
    const PW::PortalRooms& Rooms() { return World().Resource<PW::GameRules>()->portalRooms; }
    // One input held for a number of steps, the body after each.
    std::vector<PW::PlayerBody> Walk(const K::EntityId id, const PW::PlayerInput& input, const int steps) {
        std::vector<PW::PlayerBody> bodies;
        for (int i = 0; i < steps; ++i) {
            Steer(id, input);
            Run(1);
            bodies.push_back(Body(id));
        }
        return bodies;
    }
    PW::ShotRecord Fire(const K::EntityId id, const Math::Vec3 at) {
        PW::PlayerInput look = LookFrom(Eye(id), at);
        Steer(id, look);
        Run(20);
        look.Press(PW::kPressFire, true);
        Steer(id, look);
        Run(1);
        const PW::ShotRecord shot = *World().Get<PW::ShotRecord>(id);
        look.Press(PW::kPressFire, false);
        Steer(id, look);
        return shot;
    }
    Math::Vec3 Eye(const K::EntityId id) { return Body(id).feet + Math::Vec3{0.0F, 1.6F, 0.0F}; }
};

} // namespace

TEST_CASE("world: portal rooms: a player walks into the shell and on into the room, at its pace, and back out where it went in") {
    PortalMatch match;
    const K::EntityId id = match.AddPlayer({5.0F, 0.0F, 11.0F}, kIn);
    match.Run(4);
    float before = match.Body(id).feet.z;
    const std::vector<PW::PlayerBody> in = match.Walk(id, Look(kIn, 1.0F), 60);
    const auto through = std::find_if(in.begin(), in.end(), [](const PW::PlayerBody& body) { return InRoom(body.feet); });
    REQUIRE_MESSAGE(through != in.end(), "[portal-walk-in]");
    const float step = before - in.front().feet.z;
    REQUIRE(step > 0.03F);
    // One way the whole time: from the doorway's plane on, the room's z goes on from the shell's.
    for (const PW::PlayerBody& body : in) {
        const float now = InRoom(body.feet) ? 10.0F + body.feet.z : body.feet.z;
        CHECK_MESSAGE(before - now == doctest::Approx(step).epsilon(0.01), "[portal-walk-pace] each step as long as the first");
        CHECK_MESSAGE(std::abs(Math::WrapRadians(body.yaw - kIn)) < 1e-4F, "[portal-walk-in] the view does not turn");
        CHECK_MESSAGE(body.grounded == 1, "[portal-walk-in] on the floor all along");
        before = now;
    }
    CHECK_MESSAGE(through->crossings == 1U, "[portal-walk-in]");
    CHECK_MESSAGE(in.back().crossings == 1U, "[portal-walk-in] once");
    CHECK_MESSAGE(std::abs(through->feet.x - 400.0F) < 1e-3F, "[portal-walk-in] in the middle of the room's doorway");
    // Back: out of the shell, onto the map.
    const std::vector<PW::PlayerBody> out = match.Walk(id, Look(0.0F, 1.0F), 90);
    CHECK_MESSAGE(out.back().crossings == 2U, "[portal-walk-out]");
    CHECK_MESSAGE(std::all_of(out.begin(), out.end(), [](const PW::PlayerBody& body) { return body.grounded == 1; }), "[portal-walk-floor] never in the air");
    CHECK_MESSAGE(std::abs(out.back().feet.x - 5.0F) < 1e-2F, "[portal-walk-out]");
    CHECK_MESSAGE(out.back().feet.z > 10.5F, "[portal-walk-out] in front of the shell");
}

TEST_CASE("world: portal rooms: between two of other yaws the player and its walk turn, and its mouse's yaw stays its own") {
    // A quarter turn between the two.
    PortalMatch match(ShellAndRoom({.yaw = 0.5F * kPi}, {.yaw = 0.0F}));
    const K::EntityId id = match.AddPlayer({6.0F, 0.0F, 10.0F}, -0.5F * kPi);
    match.Run(4);
    const float mouse = -0.5F * kPi;
    const std::vector<PW::PlayerBody> steps = match.Walk(id, Look(mouse, 1.0F), 60);
    const PW::PlayerBody in = steps.back();
    REQUIRE_MESSAGE(InRoom(in.feet), "[portal-turn]");
    // The step it goes through in too: that step's body is sent and drawn as any other.
    for (const PW::PlayerBody& body : steps) {
        CHECK_MESSAGE(std::abs(Math::WrapRadians(body.yaw - mouse - body.viewBasis)) < 1e-4F, "[portal-turn-step] " << body.yaw);
    }
    CHECK_MESSAGE(std::abs(Math::WrapRadians(in.yaw - kPi)) < 1e-4F, "[portal-turn] into the room: " << in.yaw);
    CHECK_MESSAGE(std::abs(Math::WrapRadians(in.yaw - mouse - in.viewBasis)) < 1e-4F, "[portal-turn] the mouse's turned by the basis");
    CHECK_MESSAGE(std::abs(in.feet.x - 400.0F) < 1e-2F, "[portal-turn] straight on");
    CHECK_MESSAGE(in.feet.z < -1.0F, "[portal-turn] deeper with every step");
    // The mouse turns it from there as anywhere.
    match.Walk(id, Look(mouse + 0.3F), 1);
    CHECK_MESSAGE(std::abs(Math::WrapRadians(match.Body(id).yaw - in.yaw - 0.3F)) < 1e-4F, "[portal-turn] by as much as the mouse");
    // Out again: the basis is undone.
    match.Walk(id, Look(mouse + kPi, 1.0F), 90);
    CHECK_MESSAGE(match.Body(id).crossings == 2U, "[portal-turn-back]");
    CHECK_MESSAGE(std::abs(match.Body(id).viewBasis) < 1e-4F, "[portal-turn-back] " << match.Body(id).viewBasis);
}

// Declaration 5.5 (a): every way through, the Client's prediction of each step against the Match's step of that tick. The
// two are turned against each other by odd angles, so a turn that is not the same bits at both ends would show.
TEST_CASE("world: portal rooms: however a player goes through, the step its Client predicted is the Match's, bit for bit") {
    const ShellSaid shell{.yaw = 0.4F};
    const RoomSaid room{.yaw = -1.3F};
    const auto content = FurnishedWith(ShellAndRoom(shell, room));
    struct Way {
        const char* name;
        // From the doorway, in its own axes (+Z out of it): the side and the distance; the yaw it walks by, from straight in.
        float side, turned;
        PW::PlayerInput input;
        bool out = false;
    };
    PW::PlayerInput jumping = Look(0.0F, 1.0F), crouched = Look(0.0F, 1.0F);
    jumping.Press(PW::kPressJump, true);
    crouched.Hold(PW::kHoldCrouch, true);
    const std::vector<Way> ways = {{"in", 0.0F, 0.0F, Look(0.0F, 1.0F)},          {"slanted", 0.6F, 0.6F, Look(0.0F, 1.0F)},
                                   {"jumping", 0.0F, 0.0F, jumping},              {"crouched", 0.0F, 0.0F, crouched},
                                   {"along the frame", 0.3F, 0.0F, Look(0.0F, 1.0F)}, {"backwards", 0.0F, kPi, Look(0.0F, -1.0F)},
                                   {"out", 0.0F, 0.0F, Look(0.0F, 1.0F), true}};
    for (const Way& way : ways) {
        CAPTURE(way.name);
        Session session(1, 4, BareArena(), content, {}, 60, std::nullopt, content);
        session.Frames(90);
        const K::EntityId id = PlayerOf(session.Match(), 1);
        REQUIRE(id != 0);
        const PW::PortalRooms& rooms = session.Match().Resource<PW::GameRules>()->portalRooms;
        const GYO::Engine::Portal::Opening& door = (way.out ? rooms.pairs.front().out : rooms.pairs.front().in).from;
        const Math::Vec3 outward = GYO::Engine::Portal::OutwardOf(door);
        const float straightIn = Math::WrapRadians(std::atan2(outward.x, outward.z) + kPi);
        PW::PlayerBody& body = *session.Match().GetMut<PW::PlayerBody>(id);
        body.feet = door.position + Math::Rotate(door.rotation, Math::Vec3{way.side, 0.0F, 0.9F});
        PW::PlayerInput input = way.input;
        input.yaw = Math::WrapRadians(straightIn + way.turned);
        session.Frames(20, {Look(input.yaw)});
        REQUIRE(*session.Client(0).Get<PW::PlayerBody>(id) == *session.Match().Get<PW::PlayerBody>(id));
        std::map<std::uint64_t, PW::PlayerBody> predicted, played;
        const auto note = [&] {
            predicted.try_emplace(TickOf(session.Client(0)), *session.Client(0).Get<PW::PlayerBody>(id));
            played.try_emplace(TickOf(session.Match()), *session.Match().Get<PW::PlayerBody>(id));
        };
        for (int i = 0; i < 90; ++i) {
            session.Frame({input});
            note();
        }
        for (int i = 0; i < 30; ++i) {
            session.Frame({Look(input.yaw)});
            note();
        }
        CHECK_MESSAGE(played.rbegin()->second.crossings == 1U, "[portal-ways] it went through once");
        const auto crossed = std::find_if(played.begin(), played.end(), [](const auto& at) { return at.second.crossings != 0; });
        REQUIRE(crossed != played.end());
        CHECK_MESSAGE(crossed->second.crouched == input.Held(PW::kHoldCrouch), "[portal-ways] as it went");
        std::size_t compared = 0;
        for (const auto& [tick, now] : played) {
            const auto found = predicted.find(tick);
            if (found == predicted.end()) continue;
            ++compared;
            CHECK_MESSAGE(found->second == now, "[portal-ways-bits] at tick " << tick << ", crossings " << found->second.crossings << " and " << now.crossings);
        }
        CHECK(compared > 90U);
    }
}

TEST_CASE("world: portal rooms: a doorway a little above the ground is gone through all the same: by the middle, not the feet") {
    PortalMatch match(ShellAndRoom({.at = {5.0F, 0.02F, 10.0F}}));
    const K::EntityId id = match.AddPlayer({5.0F, 0.0F, 11.0F}, kIn);
    match.Run(4);
    CHECK_MESSAGE(match.Walk(id, Look(kIn, 1.0F), 60).back().crossings == 1U, "[portal-sill]");
}

// Declaration 5.1, no step at the doorway: the arena's floor plane against the room's collider, and two colliders at other
// heights with no such plane (the shipped town's ground), where going through must not move the feet up or down.
TEST_CASE("world: portal rooms: through the doorway and back the feet stay on the ground, a plane or a collider, standing or crouched") {
    for (const bool plane : {true, false}) {
        for (const bool crouched : {false, true}) {
            CAPTURE(plane);
            CAPTURE(crouched);
            const float ground = plane ? 0.0F : 1.0F, floor = plane ? 0.0F : 3.0F;
            const auto content = FurnishedWith(ShellAndRoom({.at = {5.0F, ground, 10.0F}}, {.at = {400.0F, floor, 0.0F}}));
            if (!plane) content->arenas.at(BareArena()).floor = std::nullopt;
            PortalMatch match(content);
            if (!plane) {
                const K::EntityId slab = 6'900'101;
                match.World().Insert(slab, P::Collider{P::Shape{P::Cuboid{{10.0F, 0.5F, 10.0F}}}});
                match.World().Insert(slab, T::Transform{.translation = {10.0F, 0.5F, 10.0F}});
            }
            const K::EntityId id = match.AddPlayer({5.0F, ground + (plane ? 0.0F : 0.01F), 11.0F}, kIn);
            match.Run(4);
            PW::PlayerInput in = Look(kIn, 1.0F), out = Look(0.0F, 1.0F);
            in.Hold(PW::kHoldCrouch, crouched);
            out.Hold(PW::kHoldCrouch, crouched);
            std::vector<PW::PlayerBody> bodies = match.Walk(id, in, 90);
            CHECK_MESSAGE(bodies.back().crossings == 1U, "[portal-floor] in");
            const std::vector<PW::PlayerBody> back = match.Walk(id, out, 150);
            CHECK_MESSAGE(back.back().crossings == 2U, "[portal-floor] and out");
            bodies.insert(bodies.end(), back.begin(), back.end());
            for (const PW::PlayerBody& body : bodies) {
                CHECK_MESSAGE(body.grounded == 1, "[portal-floor] never in the air");
                CHECK_MESSAGE(body.crouched == (crouched ? 1 : 0), "[portal-floor]");
                const float above = body.feet.y - (InRoom(body.feet) ? floor : ground);
                CHECK_MESSAGE((plane ? above > -1e-4F && above < 0.012F : std::abs(above - 0.01F) < 2e-3F), "[portal-floor] above it: " << above);
            }
        }
    }
}

// Declaration 5.5 (b): the Client's own body put wrong just before the doorway, so its prediction goes through a few steps
// too early, too late, or where the Match's does not at all.
TEST_CASE("world: portal rooms: a prediction that goes through at another step than the Match, or alone, comes back to the Match's place and facing") {
    const auto content = FurnishedWith(ShellAndRoom({.yaw = 0.4F}, {.yaw = -1.3F}));
    for (const auto& [name, ahead, steps] : {std::tuple{"early", 0.1F, 60}, std::tuple{"late", -0.15F, 60}, std::tuple{"alone", 0.1F, 1}}) {
        CAPTURE(name);
        Session session(1, 4, BareArena(), content, {}, 60, std::nullopt, content);
        session.Frames(90);
        const K::EntityId id = PlayerOf(session.Match(), 1);
        REQUIRE(id != 0);
        const GYO::Engine::Portal::Opening door = session.Match().Resource<PW::GameRules>()->portalRooms.pairs.front().in.from;
        const Math::Vec3 outward = GYO::Engine::Portal::OutwardOf(door);
        const float in = Math::WrapRadians(std::atan2(outward.x, outward.z) + kPi);
        session.Match().GetMut<PW::PlayerBody>(id)->feet = door.position + outward * 0.12F;
        session.Frames(20, {Look(in)});
        K::World& client = session.Client(0);
        REQUIRE(*client.Get<PW::PlayerBody>(id) == *session.Match().Get<PW::PlayerBody>(id));
        PW::PlayerBody& wrong = *client.GetMut<PW::PlayerBody>(id);
        wrong.feet = wrong.feet - outward * ahead;
        // The step each first went through in.
        std::uint64_t atClient = 0, atMatch = 0;
        const auto note = [&] {
            if (atClient == 0 && client.Get<PW::PlayerBody>(id)->crossings != 0) atClient = TickOf(client);
            if (atMatch == 0 && session.Match().Get<PW::PlayerBody>(id)->crossings != 0) atMatch = TickOf(session.Match());
        };
        for (int i = 0; i < steps; ++i) {
            session.Frame({Look(in, 1.0F)});
            note();
        }
        for (int i = 0; i < 60; ++i) {
            session.Frame({Look(in)});
            note();
        }
        REQUIRE_MESSAGE(atClient != atMatch, "the premise: the prediction was wrong at the doorway");
        CHECK_MESSAGE((atMatch != 0) == (steps > 1), "[portal-corrected] the Match's own way");
        CHECK_MESSAGE(*client.Get<PW::PlayerBody>(id) == *session.Match().Get<PW::PlayerBody>(id), "[portal-corrected] the place, the facing and the count");
    }
}

TEST_CASE("world: portal rooms: a body in the room is kept in it, and the map's bounds keep the others as before") {
    // The room's walls taken away: its bounds alone hold.
    PortalMatch match;
    match.World().Despawn(PW::SceneEntity(kRoomId));
    const K::EntityId id = match.AddPlayer({407.0F, 0.0F, -8.0F}, 0.5F * kPi);
    match.Run(4);
    CHECK_MESSAGE(match.Walk(id, Look(0.5F * kPi, 1.0F), 60).back().feet.x == doctest::Approx(407.75F), "[portal-room-kept] its side");
    match.World().GetMut<PW::PlayerBody>(id)->feet = {400.0F, 0.0F, -15.0F};
    CHECK_MESSAGE(match.Walk(id, Look(kPi, 1.0F), 60).back().feet.z == doctest::Approx(-15.75F), "[portal-room-kept] its end");
    // On the map, the walls taken away too.
    for (const K::EntityId wall : match.World().Keys<P::Collider>()) {
        if (match.World().Get<PW::PlayerBody>(wall) == nullptr && match.World().Get<PW::Item>(wall) == nullptr) match.World().Despawn(wall);
    }
    match.World().GetMut<PW::PlayerBody>(id)->feet = {5.0F, 0.0F, 19.0F};
    CHECK_MESSAGE(match.Walk(id, Look(0.0F, 1.0F), 60).back().feet.z == doctest::Approx(19.75F), "[portal-map-kept]");
}

// Declaration 5.5 (d).
TEST_CASE("world: portal rooms: a shot goes through the doorway once, with what is left of its range") {
    PortalMatch match;
    const K::EntityId shooter = match.AddPlayer({5.0F, 0.0F, 13.0F}, kIn);
    const K::EntityId target = match.AddPlayer({400.0F, 0.0F, -5.0F}, 0.0F);
    match.Run(4);
    // The chest of the one in the room, as it is seen through the doorway.
    const Math::Vec3 chest{5.0F, 1.2F, 5.0F};
    const std::uint32_t full = match.Combat(target).hp;
    const PW::ShotRecord hit = match.Fire(shooter, chest);
    CHECK_MESSAGE(hit.kind == sim::ShotHitKind::Body, "[portal-shot]");
    CHECK_MESSAGE(hit.target == target, "[portal-shot]");
    CHECK_MESSAGE(match.Combat(target).hp < full, "[portal-shot] it hurts");
    CHECK_MESSAGE((hit.distance > 7.0F && hit.distance < 8.2F), "[portal-shot] both ways together: " << hit.distance);
    REQUIRE(match.World().Get<PW::HitLog>(target)->hits.size() == 1U);
    // Nobody in the way: the room's far wall.
    match.World().GetMut<PW::PlayerBody>(target)->feet = {405.0F, 0.0F, -5.0F};
    const PW::ShotRecord wall = match.Fire(shooter, {5.0F, 1.6F, 5.0F});
    CHECK_MESSAGE(wall.kind == sim::ShotHitKind::World, "[portal-shot-wall]");
    CHECK_MESSAGE(wall.distance == doctest::Approx(3.0F + 16.0F).epsilon(1e-3), "[portal-shot-wall] " << wall.distance);
    // The frame, the shell's side and its back stop it before.
    const PW::ShotRecord frame = match.Fire(shooter, {5.6F, 1.6F, 10.0F});
    CHECK_MESSAGE(frame.kind == sim::ShotHitKind::World, "[portal-shot-frame]");
    CHECK_MESSAGE(frame.distance < 3.2F, "[portal-shot-frame] " << frame.distance);
    match.World().GetMut<PW::PlayerBody>(shooter)->feet = {8.0F, 0.0F, 9.2F};
    CHECK_MESSAGE(match.Fire(shooter, {5.0F, 1.6F, 9.2F}).distance == doctest::Approx(2.2F).epsilon(1e-3), "[portal-shot-side]");
    // Something in the room before the one aimed at.
    match.World().GetMut<PW::PlayerBody>(shooter)->feet = {5.0F, 0.0F, 13.0F};
    match.World().GetMut<PW::PlayerBody>(target)->feet = {400.0F, 0.0F, -5.0F};
    const K::EntityId box = 6'900'100;
    match.World().Insert(box, P::Collider{P::Shape{P::Cuboid{{1.0F, 2.0F, 0.1F}}}});
    match.World().Insert(box, T::Transform{Math::Vec3{400.0F, 1.0F, -3.0F}});
    const std::uint32_t left = match.Combat(target).hp;
    const PW::ShotRecord behind = match.Fire(shooter, chest);
    CHECK_MESSAGE(behind.kind == sim::ShotHitKind::World, "[portal-shot-behind]");
    CHECK_MESSAGE(match.Combat(target).hp == left, "[portal-shot-behind] whole");
    match.World().Despawn(box);
    // Across the doorway: the one in the room stands where the straight line from the map leads, 5 m behind it.
    match.World().GetMut<PW::PlayerBody>(shooter)->feet = {6.0F, 0.0F, 13.0F};
    match.World().GetMut<PW::PlayerBody>(target)->feet = {400.0F - 5.0F / 3.0F, 0.0F, -5.0F};
    CHECK_MESSAGE(match.Fire(shooter, {5.0F - 5.0F / 3.0F, 1.2F, 5.0F}).target == target, "[portal-shot-across]");
    // Out of the room too.
    match.World().GetMut<PW::PlayerBody>(shooter)->feet = {400.0F, 0.0F, -3.0F};
    match.World().GetMut<PW::PlayerBody>(target)->feet = {5.0F, 0.0F, 13.0F};
    CHECK_MESSAGE(match.Fire(shooter, {400.0F, 1.2F, 3.0F}).target == target, "[portal-shot-out]");
}

TEST_CASE("world: portal rooms: a shot meets one gone out of the room since where its shooter saw it, and never on the way between the two") {
    PortalMatch match(Rewinding(300, FurnishedWith(ShellAndRoom())));
    const K::EntityId shooter = match.AddPlayer({5.0F, 0.0F, 13.0F}, kIn);
    const K::EntityId target = match.AddPlayer({400.0F, 0.0F, -5.0F}, 0.0F);
    match.Run(20);
    const std::uint64_t inside = TickOf(match.World());
    const Math::Vec3 out{8.0F, 0.0F, 7.0F};
    {
        auto body = match.World().GetMut<PW::PlayerBody>(target);
        body->feet = out;
        body->crossings = 1;
    }
    match.Run(1);
    // Its chest in the room, as it is seen through the doorway, at a time between the step before and the one it came out in.
    const Math::Vec3 seen{5.0F, 1.2F, 5.0F};
    CHECK_MESSAGE(match.FireSeeing(shooter, seen, static_cast<double>(inside) + 0.5).target == target, "[pvp-lag-portal]");
    match.Run(14);
    CHECK_MESSAGE(match.FireSeeing(shooter, seen, static_cast<double>(inside + 1)).kind == sim::ShotHitKind::World, "[pvp-lag-portal] out of it by then");
}

TEST_CASE("world: portal rooms: of two shells each leads into its own room, and a shot out of one does not go into the other") {
    // The second faces the first, 4 m before it.
    PortalMatch match(ShellAndRoom() + ", " + ShellObject({.at = {5.0F, 0.0F, 14.0F}, .yaw = kPi, .to = 952}, 902) + ", " +
                      RoomObject({.at = {400.0F, 0.0F, 300.0F}}, 952));
    const K::EntityId id = match.AddPlayer({5.0F, 0.0F, 13.0F}, 0.0F);
    match.Run(4);
    CHECK_MESSAGE(match.Walk(id, Look(0.0F, 1.0F), 60).back().feet.z > 200.0F, "[portal-two] the second's room");
    match.World().GetMut<PW::PlayerBody>(id)->feet = {400.0F, 0.0F, -3.0F};
    match.World().GetMut<PW::PlayerBody>(id)->viewBasis = 0.0F;
    const PW::ShotRecord shot = match.Fire(id, {400.0F, 1.6F, 5.0F});
    CHECK_MESSAGE(shot.kind == sim::ShotHitKind::World, "[portal-shot-once]");
    CHECK_MESSAGE(shot.distance == doctest::Approx(3.0F + 5.5F).epsilon(1e-3), "[portal-shot-once] the second shell's back: " << shot.distance);
    const Math::Vec3 other{400.0F, 0.0F, 295.0F};
    CHECK_MESSAGE(Math::Length(match.Rooms().SeenFrom({400.0F, 0.0F, -3.0F}, other) - other) == 0.0F, "[portal-two] no doorway between the rooms");
}

TEST_CASE("world: portal rooms: a shot's range is of both its ways together") {
    for (const auto& [range, reached] : {std::pair{8.5F, true}, std::pair{7.0F, false}}) {
        CAPTURE(range);
        const auto content = FurnishedWith(ShellAndRoom());
        for (auto& weapon : content->weapons) weapon.rules.shotRange = range;
        PortalMatch match(content);
        const K::EntityId shooter = match.AddPlayer({5.0F, 0.0F, 13.0F}, kIn);
        const K::EntityId target = match.AddPlayer({400.0F, 0.0F, -5.0F}, 0.0F);
        match.Run(4);
        const PW::ShotRecord shot = match.Fire(shooter, {5.0F, 1.2F, 5.0F});
        CHECK_MESSAGE((shot.target == target) == reached, "[portal-shot-range]");
        if (!reached) CHECK_MESSAGE(shot.kind == sim::ShotHitKind::Miss, "[portal-shot-range]");
    }
}

// Declaration 5.5 (e): the same players do the same things on the bare arena and where a portal stands out of their way.
TEST_CASE("world: portal rooms: away from a portal nothing is other than without one, bit for bit") {
    PortalMatch with(ShellAndRoom({.at = {10.0F, 0.0F, 5.0F}})), without(std::make_shared<PW::GameContent>(*ShippedContent()));
    REQUIRE(without.Rooms().pairs.empty());
    std::vector<K::EntityId> ids;
    for (PortalMatch* match : {&with, &without}) {
        ids = {match->AddPlayer({6.0F, 0.0F, 14.0F}, 0.3F), match->AddPlayer({8.0F, 0.0F, 15.5F}, -2.0F)};
        match->Run(4);
    }
    for (int i = 0; i < 160; ++i) {
        PW::PlayerInput input = Look(0.3F + 0.05F * static_cast<float>(i), 1.0F, i % 40 < 20 ? 0.5F : -0.5F);
        input.Press(PW::kPressJump, i % 50 == 10);
        input.Hold(PW::kHoldCrouch, i % 60 > 45);
        input.Press(PW::kPressFire, i % 20 == 5);
        for (PortalMatch* match : {&with, &without}) {
            match->Steer(ids[0], input);
            match->Steer(ids[1], Look(-2.0F, -0.5F));
            match->Run(1);
        }
        for (const K::EntityId id : ids) {
            CHECK_MESSAGE(with.Body(id) == without.Body(id), "[portal-none-walk] step " << i);
            CHECK_MESSAGE(*with.World().Get<PW::ShotRecord>(id) == *without.World().Get<PW::ShotRecord>(id), "[portal-none-shot] step " << i);
        }
    }
    CHECK(with.Body(ids[0]).crossings == 0U);
}

// Declaration 5.5 (f): the new life has nothing of the portals the old one went through.
TEST_CASE("world: portal rooms: one who dies in the room lies there, and its next life stands on the map and faces as its spawn says") {
    PortalMatch match(ShellAndRoom({.yaw = 0.5F * kPi}));
    const K::EntityId id = match.AddPlayer({6.0F, 0.0F, 10.0F}, -0.5F * kPi);
    match.Run(4);
    match.Walk(id, Look(-0.5F * kPi, 1.0F), 60);
    REQUIRE(InRoom(match.Body(id).feet));
    REQUIRE(std::abs(match.Body(id).viewBasis) > 1.0F);
    const K::EntityId other = match.AddPlayer({400.0F, 0.0F, -8.0F}, 0.0F);
    match.World().GetMut<PW::PlayerCombat>(id)->hp = 1;
    match.Run(2);
    REQUIRE(match.Fire(other, match.Body(id).feet + Math::Vec3{0.0F, 1.2F, 0.0F}).target == id);
    REQUIRE(match.Combat(id).life == sim::LifeState::Dead);
    const std::vector<K::EntityId> corpses = match.World().Keys<PW::Corpse>();
    REQUIRE(corpses.size() == 1U);
    CHECK_MESSAGE(InRoom(match.World().Get<PW::Corpse>(corpses.front())->at), "[portal-death-room]");
    for (int i = 0; i < 64 * 20 && match.Combat(id).life == sim::LifeState::Dead; ++i) match.Run(1);
    REQUIRE(match.Combat(id).life == sim::LifeState::Alive);
    CHECK_MESSAGE(!InRoom(match.Body(id).feet), "[portal-respawn]");
    const auto& spawns = ShippedContent()->arenas.at(BareArena()).spawns;
    CHECK_MESSAGE(std::any_of(spawns.begin(), spawns.end(), [&](const sim::SpawnPoint& spawn) {
                      return Math::Length(spawn.position - match.Body(id).feet) < 0.1F && std::abs(Math::WrapRadians(spawn.yaw - match.Body(id).yaw)) < 1e-3F;
                  }), "[portal-respawn] as its spawn says: " << match.Body(id).yaw);
    CHECK_MESSAGE(match.Body(id).viewBasis == 0.0F, "[portal-respawn] its view is its mouse's");
    CHECK_MESSAGE(match.Body(id).crossings == 0U, "[portal-respawn]");
    // The rules of another arena have none of this one's rooms.
    CHECK_MESSAGE(MatchRules(*FurnishedWith(ShellAndRoom())).portalRooms.pairs.empty(), "[portal-other-arena]");
}

// Declaration 5.5 (g): half of it in the doorway, its middle still on the map.
TEST_CASE("world: portal rooms: one who dies in the doorway lies on its middle's side, and is searched from there") {
    PortalMatch match;
    const K::EntityId id = match.AddPlayer({5.0F, 0.0F, 10.05F}, kIn);
    const K::EntityId other = match.AddPlayer({5.0F, 0.0F, 12.5F}, kIn);
    match.World().GetMut<PW::PlayerCombat>(id)->hp = 1;
    match.Run(2);
    REQUIRE(match.Fire(other, {5.0F, 1.2F, 10.05F}).target == id);
    const std::vector<K::EntityId> corpses = match.World().Keys<PW::Corpse>();
    REQUIRE(corpses.size() == 1U);
    const K::EntityId corpse = corpses.front();
    CHECK_MESSAGE(Math::Length(match.World().Get<PW::Corpse>(corpse)->at - Math::Vec3{5.0F, 0.0F, 10.05F}) < 1e-2F, "[portal-death-doorway]");
    match.Run(3);
    const T::Transform* box = match.World().Get<T::Transform>(corpse);
    REQUIRE(box != nullptr);
    CHECK_MESSAGE(!InRoom(box->translation), "[portal-death-doorway] its box too");
    // Within reach of it, on the map.
    match.World().GetMut<PW::PlayerBody>(other)->feet = {5.3F, 0.0F, 10.7F};
    PW::PlayerInput look = LookFrom(match.Eye(other), box->translation);
    look.Press(PW::kPressInteract, true);
    match.Walk(other, look, 1);
    look.Press(PW::kPressInteract, false);
    match.Walk(other, look, 1);
    CHECK_MESSAGE(match.World().Get<PW::Searching>(other)->holder == corpse, "[portal-death-doorway] searched from the map");
}

TEST_CASE("world: portal rooms: what is dropped before a doorway lies at the feet, on the player's side; in the room, ahead as anywhere") {
    ItemMatch match(FurnishedWith(ShellAndRoom()), BareArena());
    const float distance = match.World().Resource<PW::GameRules>()->tables.groundItems.dropDistance;
    const auto dropped = [&](const Math::Vec3 feet, const float yaw) {
        const K::EntityId id = match.Carrying({Entry("nail_ammo", "pocket_1", 0, 20)}, feet, yaw);
        match.Run(2);
        const K::EntityId item = match.InSlot(id, kPocket1);
        REQUIRE(!match.Ask(id, Drop(item)).refused);
        REQUIRE(match.World().Get<PW::OnGround>(item) != nullptr);
        const Math::Vec3 at = match.World().Get<PW::OnGround>(item)->position;
        match.World().GetMut<PW::PlayerBody>(id)->feet = {3.0F, 0.0F, 17.0F};
        return at - feet;
    };
    REQUIRE(distance > 0.4F);
    CHECK_MESSAGE(Math::Length(dropped({5.0F, 0.0F, 10.35F}, kIn)) < 0.05F, "[portal-drop-doorway] before the shell's");
    CHECK_MESSAGE(Math::Length(dropped({400.0F, 0.0F, -0.35F}, 0.0F)) < 0.05F, "[portal-drop-doorway] before the room's");
    CHECK_MESSAGE(Math::Length(dropped({400.0F, 0.0F, -8.0F}, 0.0F) - Math::Vec3{0.0F, 0.0F, distance}) < 0.05F, "[portal-drop-room]");
    match.World().Despawn(PW::SceneEntity(kRoomId));
    match.Run(2);
    CHECK_MESSAGE(Math::Length(dropped({407.7F, 0.0F, -8.0F}, 0.5F * kPi)) < 0.05F, "[portal-drop-room-bounds]");
    // On the map, its walls taken away too.
    for (const K::EntityId wall : match.World().Keys<P::Collider>()) {
        if (match.World().Get<PW::PlayerBody>(wall) == nullptr && match.World().Get<PW::Item>(wall) == nullptr) match.World().Despawn(wall);
    }
    match.Run(2);
    CHECK_MESSAGE(Math::Length(dropped({0.3F, 0.0F, 15.0F}, -0.5F * kPi)) < 0.05F, "[portal-drop-map-bounds]");
}

TEST_CASE("world: portal rooms: where a hit came from is behind the doorway, from the other side; on one side it is where it is") {
    const PW::PortalRooms rooms = FurnishedWith(ShellAndRoom())->scenes.at(BareArena()).portalRooms;
    const Math::Vec3 map{5.0F, 0.0F, 13.0F}, room{402.0F, 0.0F, -5.0F};
    CHECK_MESSAGE(Math::Length(rooms.SeenFrom(map, room) - Math::Vec3{7.0F, 0.0F, 5.0F}) < 1e-3F, "[portal-hit-from] from the map");
    CHECK_MESSAGE(Math::Length(rooms.SeenFrom(room, map) - Math::Vec3{400.0F, 0.0F, 3.0F}) < 1e-3F, "[portal-hit-from] from the room");
    CHECK_MESSAGE(Math::Length(rooms.SeenFrom(map, {3.0F, 0.0F, 3.0F}) - Math::Vec3{3.0F, 0.0F, 3.0F}) == 0.0F, "[portal-hit-from] on the map");
    CHECK_MESSAGE(Math::Length(rooms.SeenFrom(room, {401.0F, 0.0F, -9.0F}) - Math::Vec3{401.0F, 0.0F, -9.0F}) == 0.0F, "[portal-hit-from] in the room");
}

TEST_CASE("world: portal rooms: the walls of both leave no gap but the doorway, and the shell's outside is the box it says") {
    PortalMatch match;
    // The nearest of an object's walls along a ray towards a point, against how far the point is.
    const auto off = [&](const std::uint32_t object, const Math::Vec3 from, const Math::Vec3 to) {
        const K::EntityId id = PW::SceneEntity(object);
        const T::Transform& at = *match.World().Get<T::Transform>(id);
        const float away = Math::Length(to - from);
        const auto hit = P::CastRay(match.World().Get<P::Collider>(id)->shape, P::Pose{at.translation, at.rotation}, Math::Ray{from, (to - from) * (1.0F / away)}, 100.0F);
        return hit ? std::abs(hit->t - away) : 100.0F;
    };
    // On each side of a box: its middle and 5 cm from its edges.
    const auto onSides = [](const Math::Vec3 middle, const Math::Vec3 half, const auto& check) {
        for (const float side : {-1.0F, 1.0F}) {
            for (const float u : {-1.0F, 0.0F, 1.0F}) {
                for (const float v : {-1.0F, 0.0F, 1.0F}) {
                    check(middle + Math::Vec3{side * half.x, u * (half.y - 0.05F), v * (half.z - 0.05F)}, Math::Vec3{side, 0.0F, 0.0F});
                    check(middle + Math::Vec3{u * (half.x - 0.05F), side * half.y, v * (half.z - 0.05F)}, Math::Vec3{0.0F, side, 0.0F});
                    check(middle + Math::Vec3{u * (half.x - 0.05F), v * (half.y - 0.05F), side * half.z}, Math::Vec3{0.0F, 0.0F, side});
                }
            }
        }
    };
    const Math::Vec3 inside{400.0F, 3.0F, -8.0F};
    onSides(inside, {8.0F, 3.0F, 8.0F}, [&](const Math::Vec3 at, Math::Vec3) {
        if (at.z == 0.0F && at.x == 400.0F && at.y < 2.1F) return;  // the doorway
        CHECK_MESSAGE(off(kRoomId, inside, at) < 1e-3F, "[portal-closed] the room at " << at.x << ", " << at.y << ", " << at.z);
    });
    onSides({5.0F, 1.35F, 9.2F}, {0.8F, 1.35F, 0.8F}, [&](const Math::Vec3 at, const Math::Vec3 outward) {
        if (outward.y < 0.0F || (outward.z > 0.0F && at.x == 5.0F && at.y < 2.1F)) return;  // no floor of its own; the doorway
        CHECK_MESSAGE(off(kShellId, at + outward, at) < 1e-3F, "[portal-closed] the shell at " << at.x << ", " << at.y << ", " << at.z);
    });
}

TEST_CASE("world: portal rooms: what a scene may not say of them, over the whole file: the object, the field and what is wrong") {
    const auto says = [](const std::string& objects, const std::string& what) {
        std::string error;
        const auto scene = LinkedScene(*ShippedContent(), objects, BareArena(), error);
        CHECK_FALSE_MESSAGE(scene.has_value(), "[portal-scene] refused: " << what);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[portal-scene] expected '" << what << "', read: " << error);
    };
    const std::string shell = "object 0 (id 901): kind 'portal_shells': ", room = "object 1 (id 951): kind 'portal_rooms': ";
    says(ShellObject({.to = 952}) + ", " + RoomObject(), shell + "to 952 is no portal room");
    says(ShellObject({.to = 901}) + ", " + RoomObject(), shell + "to 901 is no portal room");
    says(ShellAndRoom({.to = 0}), shell + "to is not the id of an object");
    says(ShellAndRoom() + ", " + ShellObject({.at = {14.0F, 0.0F, 5.0F}}, 902),
         "object 2 (id 902): kind 'portal_shells': to 951 is the room another shell leads into (901)");
    for (const std::string wrong : {"0.9", "[0.9]", "[0.9, 2.1, 1]"}) {
        std::string objects = ShellAndRoom();
        const std::size_t from = objects.find("\"opening\": ") + 11;
        objects.replace(from, objects.find(", \"color\"") - from, wrong);
        says(objects, "opening is not two numbers");
    }
    says(ShellAndRoom({.opening = {0.49F, 2.1F}}), shell + "opening is smaller than a player");
    says(ShellAndRoom({.opening = {0.9F, 1.79F}}), shell + "opening is smaller than a player");
    says(ShellAndRoom({.opening = {1.4F, 2.1F}}), shell + "opening leaves nothing of the front");
    says(ShellAndRoom({.opening = {0.9F, 2.65F}}), shell + "opening leaves nothing of the front");
    says(ShellAndRoom({}, {.size = {0.9F, 6.0F, 16.0F}}), shell + "opening is not smaller than the wall of its room");
    says(ShellAndRoom({}, {.size = {16.0F, 2.1F, 16.0F}}), shell + "opening is not smaller than the wall of its room");
    says(ShellAndRoom({.size = {1.6F, 2.7F, 0.69F}}), shell + "size is less than 0.70 m deep");
    says(ShellAndRoom({}, {.at = {400.0F, -10.0F, 0.0F}}), room + "at is not above the arena's kill height");
    says(ShellAndRoom({}, {.at = {400.0F, -0.1F, 0.0F}}), room + "at is below the arena's floor");
    says(ShellAndRoom({}, {.at = {225.0F, 0.0F, 0.0F}}), room + "at is less than 200.00 m from the map");
    says(ShellAndRoom() + ", " + ShellObject({.at = {14.0F, 0.0F, 5.0F}, .to = 952}, 902) + ", " + RoomObject({.at = {400.0F, 0.0F, 215.0F}}, 952),
         "object 3 (id 952): kind 'portal_rooms': at is less than 200.00 m from the room 951");
    std::string error;
    // By the circle around all of the room, which goes on away from the way it faces: 0.1 m either side of far enough, before
    // the map and behind it.
    for (const auto& [tooNear, enough, yaw] : {std::tuple{-204.6F, -204.8F, 0.0F}, std::tuple{224.6F, 224.8F, kPi}}) {
        says(ShellAndRoom({}, {.at = {10.0F, 0.0F, tooNear}, .yaw = yaw}), room + "at is less than 200.00 m from the map");
        CHECK_MESSAGE(LinkedScene(*ShippedContent(), ShellAndRoom({}, {.at = {10.0F, 0.0F, enough}, .yaw = yaw}), BareArena(), error).has_value(),
                      "[portal-scene] just far enough from the map: " << error);
    }
    CHECK_MESSAGE(LinkedScene(*ShippedContent(),
                              ShellAndRoom() + ", " + ShellObject({.at = {14.0F, 0.0F, 5.0F}, .to = 952}, 902) + ", " +
                                  RoomObject({.at = {400.0F, 0.0F, 240.0F}}, 952),
                              BareArena(), error)
                      .has_value(),
                  "[portal-scene] two of them, far enough apart: " << error);
}

TEST_CASE("world: portal rooms: a room no shell leads into is left out, wherever it is said to be, and the map is played without it") {
    std::string error;
    const auto beside = LinkedScene(*ShippedContent(), ShellAndRoom() + ", " + RoomObject({.at = {5.0F, -50.0F, 5.0F}}, 952), BareArena(), error);
    REQUIRE_MESSAGE(beside.has_value(), "[portal-alone] " << error);
    CHECK_MESSAGE(beside->objects.size() == 2U, "[portal-alone] the shell and its room stay");
    CHECK_MESSAGE(beside->portalRooms.pairs.size() == 1U, "[portal-alone]");
    const auto alone = LinkedScene(*ShippedContent(), RoomObject(), BareArena(), error);
    REQUIRE_MESSAGE((alone.has_value() && alone->objects.empty()), "[portal-alone] " << error);
    PortalMatch match(RoomObject());
    const K::EntityId id = match.AddPlayer({5.0F, 0.0F, 11.0F}, kIn);
    match.Run(4);
    CHECK_MESSAGE(match.Walk(id, Look(kIn, 1.0F), 60).back().crossings == 0U, "[portal-alone]");
}

TEST_CASE("world: portal rooms: a content whose scene links a room that is not there does not load, and says which map") {
    const ContentFolder folder;
    folder.Write("scenes/pvp_arena.json", SceneOf(ShellObject()));
    std::string error;
    CHECK_FALSE(PW::LoadGameContent(folder.root.string(), error).has_value());
    CHECK_MESSAGE(error.find("pvp_arena.json: its scene") != std::string::npos, "[portal-load] " << error);
    CHECK_MESSAGE(error.find("object 0 (id 901): kind 'portal_shells': to 951 is no portal room") != std::string::npos, "[portal-load] " << error);
}

TEST_CASE("world: portal rooms: the scene digest counts where they are, their sizes and which room a shell leads into, not their colors") {
    const auto digest = [](const std::string& objects) {
        const auto& content = *ShippedContent();
        std::string error;
        const auto scene = PW::ParseScene(SceneOf(objects), content.kinds, PW::SceneTables{}, error);
        REQUIRE_MESSAGE(scene.has_value(), error);
        return PW::SceneDigest(*scene);
    };
    const std::uint64_t base = digest(ShellAndRoom());
    CHECK_MESSAGE(digest(ShellAndRoom({.to = 952})) != base, "[portal-digest] to alone");
    CHECK_MESSAGE(digest(ShellAndRoom({.at = {5.0F, 0.0F, 10.5F}})) != base, "[portal-digest] a shell's at");
    CHECK_MESSAGE(digest(ShellAndRoom({.yaw = 0.1F})) != base, "[portal-digest] a shell's yaw");
    CHECK_MESSAGE(digest(ShellAndRoom({.size = {1.6F, 2.7F, 1.7F}})) != base, "[portal-digest] a shell's size");
    CHECK_MESSAGE(digest(ShellAndRoom({.opening = {1.0F, 2.1F}})) != base, "[portal-digest] the opening's width");
    CHECK_MESSAGE(digest(ShellAndRoom({.opening = {0.9F, 2.2F}})) != base, "[portal-digest] the opening's height");
    CHECK_MESSAGE(digest(ShellAndRoom({}, {.at = {401.0F, 0.0F, 0.0F}})) != base, "[portal-digest] a room's at");
    CHECK_MESSAGE(digest(ShellAndRoom({}, {.yaw = 0.1F})) != base, "[portal-digest] a room's yaw");
    CHECK_MESSAGE(digest(ShellAndRoom({}, {.size = {16.0F, 6.0F, 17.0F}})) != base, "[portal-digest] a room's size");
    CHECK_MESSAGE(digest(ShellAndRoom({.color = "[1, 0, 0]"}, {.floorColor = "[0, 1, 0]", .wallColor = "[0, 0, 1]", .ceilingColor = "[1, 1, 0]"})) == base, "[portal-digest] the colors are the picture's");
}
