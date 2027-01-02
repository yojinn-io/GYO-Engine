// The eye of a player that walks crouched (PlayerBody::walking, sim::EyeHeight), from outside: it goes up as the player
// goes and down as it stops, by the way it really went and together with its pose; what it collides with stays as low; both
// ends have the same bits. What a monster sees by it is MonsterMindTests.cpp's.
#include <doctest/doctest.h>

#include "PortalRoomSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/physics_3d/Collider.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace P = GYO::Engine::Physics3d;

namespace {

constexpr float kStill = 1.0F;
constexpr float kWalking = 1.25F;
constexpr float kStanding = 1.6F;
// Longer than the eye takes from one height to the other.
constexpr int kSettled = 40;

// A content whose players have their eye at these heights, whatever the shipped ones have, and there as they walk crouched.
std::shared_ptr<PW::GameContent> WalkingEye(std::shared_ptr<PW::GameContent> content, const float height = kWalking) {
    auto& characters = content->characters;
    sim::BodySize& body = characters.kinds[characters.player].bodySize;
    body.eyeHeight = kStanding;
    body.crouchEyeHeight = kStill;
    body.crouchWalkEyeHeight = height;
    content->characterDigest = PW::CharacterDigest(characters);
    return content;
}
std::shared_ptr<PW::GameContent> WalkingEye(const float height = kWalking) { return WalkingEye(std::make_shared<PW::GameContent>(*ShippedContent()), height); }

PW::PlayerInput Go(const float forward, const bool crouched, const float yaw = 0.0F) {
    PW::PlayerInput input{.forward = forward, .yaw = yaw, .present = 1};
    input.Hold(PW::kHoldCrouch, crouched);
    return input;
}

struct EyeMatch : PlayedMatch {
    explicit EyeMatch(const std::vector<Math::Aabb>& boxes, std::shared_ptr<const PW::GameContent> content = WalkingEye()) : PlayedMatch(std::move(content), 0) {
        auto built = P::BoxSet::Build(boxes);
        REQUIRE(static_cast<bool>(built));
        World().Insert(PW::kArenaEntity, P::Collider{P::Shape{std::move(*built)}});
    }
    // A player whose pose has begun: the first step that meets it only takes it down.
    K::EntityId Stand(const Math::Vec3 feet) {
        const K::EntityId id = AddPlayer(feet);
        Run(2);
        return id;
    }
    // How high the eye is over the feet.
    float Eye(const K::EntityId id) { return PW::EyeOf(World().Resource<PW::GameRules>()->characters.Player().bodySize, Body(id)).y - Body(id).feet.y; }
    // The eye's height after each of so many steps of one input. In every one the body has gone as far toward walking as its
    // pose has (but for the last hundredth, which the pose never goes), and the eye no further than that step's part.
    std::vector<float> Eyes(const K::EntityId id, const PW::PlayerInput& input, const int steps) {
        std::vector<float> eyes;
        const double transition = World().Resource<PW::GameRules>()->characters.Player().rig->rules.transitionSeconds;
        const float most = (kWalking - kStill) * static_cast<float>(static_cast<double>(kStep) / 1e9 / transition) + 1e-4F;
        Steer(id, input);
        for (int i = 0; i < steps; ++i) {
            const bool crouched = Body(id).crouched != 0;
            const float before = Eye(id);
            Run(1);
            eyes.push_back(Eye(id));
            CHECK_MESSAGE(std::abs(Body(id).walking - World().Get<PW::PlayerMotion>(id)->locomotion.moveWeight) < 0.011, "[pvp-crouch-eye-pose] step " << i);
            if (crouched && Body(id).crouched != 0) CHECK_MESSAGE(std::abs(eyes.back() - before) <= most, "[pvp-crouch-eye-smooth] step " << i);
        }
        return eyes;
    }
};

// A box out of everybody's way (a set of boxes has one at least).
const std::vector<Math::Aabb> kNoWalls{{{0.0F, -9.0F, 0.0F}, {1.0F, -8.0F, 1.0F}}};

} // namespace

TEST_CASE("world: crouch eye: it goes up as a crouched player walks and down again as it stops, and then stays the same") {
    EyeMatch match(kNoWalls);
    const K::EntityId id = match.Stand({5, 0, 5});
    CHECK_MESSAGE(match.Eyes(id, Go(0.0F, true), 4).back() == kStill, "[pvp-crouch-eye-still]");
    const std::vector<float> up = match.Eyes(id, Go(1.0F, true), kSettled);
    CHECK_MESSAGE(up.front() > kStill, "[pvp-crouch-eye-up]");
    CHECK_MESSAGE(std::ranges::is_sorted(up), "[pvp-crouch-eye-up]");
    CHECK_MESSAGE(up.back() == doctest::Approx(kWalking), "[pvp-crouch-eye-up] " << up.back());
    CHECK_MESSAGE(match.Body(id).walking == 1.0F, "[pvp-crouch-eye-arrives]");
    const std::vector<float> down = match.Eyes(id, Go(0.0F, true), kSettled);
    CHECK_MESSAGE(down.front() < kWalking, "[pvp-crouch-eye-down]");
    CHECK_MESSAGE(std::is_sorted(down.rbegin(), down.rend()), "[pvp-crouch-eye-down]");
    CHECK_MESSAGE(down.back() == kStill, "[pvp-crouch-eye-down] " << down.back());
    CHECK_MESSAGE(match.Body(id).walking == 0.0F, "[pvp-crouch-eye-arrives]");
    // Standing, walking or not, it is where it was.
    CHECK_MESSAGE(match.Eyes(id, Go(1.0F, false), kSettled).back() == doctest::Approx(kStanding), "[pvp-crouch-eye-standing]");
}

TEST_CASE("world: crouch eye: a player that pushes against a wall stands, and its eye stays down") {
    EyeMatch match({{{0.0F, 0.0F, 6.0F}, {20.0F, 3.0F, 7.0F}}});
    const K::EntityId id = match.Stand({5, 0, 5.5F});
    match.Eyes(id, Go(1.0F, true), kSettled);  // there, and a while against it
    const Math::Vec3 at = match.Body(id).feet;
    CHECK_MESSAGE(match.Eyes(id, Go(1.0F, true), kSettled).back() == kStill, "[pvp-crouch-eye-wall]");
    CHECK_MESSAGE(Math::Length(match.Body(id).feet - at) < 0.01F, "the premise: it went nowhere");
}

TEST_CASE("world: crouch eye: one that crouches as it walks, or lands crouched as it goes on, does not sink first") {
    EyeMatch match(kNoWalls);
    const K::EntityId id = match.Stand({5, 0, 3});
    match.Eyes(id, Go(1.0F, false), kSettled);
    for (const float eye : match.Eyes(id, Go(1.0F, true), 8)) CHECK_MESSAGE(eye == doctest::Approx(kWalking), "[pvp-crouch-eye-going] " << eye);
    // Up again, a jump on the way, crouched in the air until it has landed.
    match.Eyes(id, Go(1.0F, false), 8);
    PW::PlayerInput jump = Go(1.0F, false);
    jump.Press(PW::kPressJump, true);
    match.Eyes(id, jump, 1);
    REQUIRE(match.Body(id).grounded == 0);
    bool landed = false;
    for (int i = 0; i < 64; ++i) {
        const float eye = match.Eyes(id, Go(1.0F, true), 1).back();
        REQUIRE(match.Body(id).crouched == 1);
        CHECK_MESSAGE(eye == doctest::Approx(kWalking), "[pvp-crouch-eye-landing] " << eye);
        landed = landed || match.Body(id).grounded != 0;
    }
    CHECK(landed);
}

TEST_CASE("world: crouch eye: what a crouched player collides with is as low as before: it goes under what it went under, as fast") {
    // A passage 1.3 m high from z 7 to 11.
    const std::vector<Math::Aabb> passage{{{0.0F, 1.3F, 7.0F}, {20.0F, 3.0F, 11.0F}}};
    const auto walked = [&](const float eye) {
        EyeMatch match(passage, WalkingEye(eye));
        const K::EntityId id = match.AddPlayer({5, 0, 5});
        match.Steer(id, Go(1.0F, true));
        std::vector<Math::Vec3> feet;
        for (int i = 0; i < 64 * 4; ++i) {
            match.Run(1);
            feet.push_back(match.Body(id).feet);
        }
        return feet;
    };
    const std::vector<Math::Vec3> low = walked(kStill), high = walked(kWalking);
    const auto& ability = *ShippedContent()->characters.Player().movementAbility;
    CHECK_MESSAGE(low.back().z == doctest::Approx(5.0F + 4.0F * ability.movementSpeed * ability.crouchSpeedScale).epsilon(1e-3), "[pvp-crouch-eye-passage] " << low.back().z);
    bool same = true;
    for (std::size_t i = 0; i < low.size(); ++i) same = same && low[i].x == high[i].x && low[i].y == high[i].y && low[i].z == high[i].z;
    CHECK_MESSAGE(same, "[pvp-crouch-eye-passage] step by step the same way");
}

TEST_CASE("world: crouch eye: through a doorway to elsewhere it stays up: the way to there is no way it went") {
    PlayedMatch match(WalkingEye(FurnishedWith(ShellAndRoom())), 0, BareArena());
    const K::EntityId id = match.AddPlayer({5.0F, 0.0F, 12.5F}, std::numbers::pi_v<float>);
    match.Steer(id, Go(1.0F, true, std::numbers::pi_v<float>));
    match.Run(kSettled);
    REQUIRE(match.Body(id).crossings == 0U);
    REQUIRE(match.Body(id).walking == 1.0F);
    for (int i = 0; i < 90; ++i) {
        match.Run(1);
        CHECK_MESSAGE(match.Body(id).walking == 1.0F, "[pvp-crouch-eye-doorway] " << match.Body(id).crossings);
        if (match.Body(id).crossings != 0) break;
    }
    CHECK_MESSAGE(match.Body(id).crossings == 1U, "the premise: it went through");
}

TEST_CASE("world: crouch eye: the Client predicts what the Match plays, bit for bit, and takes the Match's where it was wrong") {
    const auto content = WalkingEye();
    Session session(1, 4, BareArena(), content, {}, 60, std::nullopt, content);
    session.Frames(90);
    const K::EntityId id = PlayerOf(session.Match(), 1);
    REQUIRE(id != 0);
    std::map<std::uint64_t, PW::PlayerBody> predicted, played;
    const auto note = [&] {
        predicted.try_emplace(TickOf(session.Client(0)), *session.Client(0).Get<PW::PlayerBody>(id));
        played.try_emplace(TickOf(session.Match()), *session.Match().Get<PW::PlayerBody>(id));
    };
    const float yaw = session.Match().Get<PW::PlayerBody>(id)->yaw;
    // Up and down, never quite there.
    for (int i = 0; i < 120; ++i) {
        session.Frame({Go(i / 10 % 2 == 0 ? 1.0F : 0.0F, true, yaw)});
        note();
    }
    std::size_t compared = 0, between = 0;
    for (const auto& [tick, now] : played) {
        const auto found = predicted.find(tick);
        if (found == predicted.end()) continue;
        ++compared;
        if (now.walking > 0.0F && now.walking < 1.0F) ++between;
        CHECK_MESSAGE(found->second == now, "[pvp-crouch-eye-predicted] at tick " << tick << ": " << found->second.walking << " and " << now.walking);
    }
    CHECK(compared > 90U);
    CHECK_MESSAGE(between > 60U, "the premise: most of them on the way");
    // Two worlds that differ in it alone have not the same hash.
    const auto hashed = [](const PW::PlayerBody& body) {
        K::Hasher h;
        HashValue(h, body);
        return std::vector<std::byte>(h.Data().begin(), h.Data().end());
    };
    PW::PlayerBody other = played.rbegin()->second;
    other.walking += 0.25F;
    CHECK_MESSAGE((hashed(other) != hashed(played.rbegin()->second)), "[pvp-crouch-eye-hash]");
    // Both still, and the Match's put elsewhere: the Client, which could not know, has it as it comes.
    session.Frames(60, {Go(0.0F, true, yaw)});
    REQUIRE(session.Client(0).Get<PW::PlayerBody>(id)->walking == 0.0F);
    session.Match().GetMut<PW::PlayerBody>(id)->walking = 1.0F;
    float most = 0.0F;
    for (int i = 0; i < 20; ++i) {
        session.Frame({Go(0.0F, true, yaw)});
        most = std::max(most, session.Client(0).Get<PW::PlayerBody>(id)->walking);
    }
    CHECK_MESSAGE(most > 0.0F, "[pvp-crouch-eye-wire]");
    session.Frames(60, {Go(0.0F, true, yaw)});
    CHECK(*session.Client(0).Get<PW::PlayerBody>(id) == *session.Match().Get<PW::PlayerBody>(id));
}
