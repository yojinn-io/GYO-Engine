// The player's animation rules (sim/PlayerAnimation.hpp): the gait walks cycles at the speed, backward counts down,
// a teleport is not walked, the move eases in, the jump runs its phases, and the values the animation profile picks
// by (ProfileValuesOf): each action of this life on its own with its progress (which one shows is the profile's:
// world/AnimationProfileTests.cpp), the death, the aim between up and down, the lowered pose of a change of weapons,
// each set's shot span; and the animation set's file.
#include <doctest/doctest.h>

#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::sim;

namespace {
AnimationRules Rules() {
    AnimationRules rules;
    rules.walkCycleDistance = 1.0;
    rules.jogCycleDistance = 4.0;
    // Three sets (the character's and two weapons'), each with the presentation's shot span.
    rules.setShotSeconds.assign(3, rules.shotSeconds);
    return rules;
}
AnimationInput At(const double seconds, const float z, const bool grounded = true) {
    AnimationInput input;
    input.seconds = seconds;
    input.feet = {0, 0, z};
    input.grounded = grounded;
    return input;
}
} // namespace

TEST_CASE("PvP animation: walking forward adds cycles, backward takes them away, a teleport adds none") {
    const AnimationRules rules = Rules();
    Locomotion state;
    Advance(state, At(0, 0), rules);
    for (int i = 1; i <= 64; ++i) Advance(state, At(i / 64.0, static_cast<float>(3.0 * i / 64.0)), rules);
    // 3 units at 3 units a second: the jog's share follows the speed, the cycle distance between walk and jog.
    const double jog = (3.0 - rules.walkNativeSpeed) / (rules.jogNativeSpeed - rules.walkNativeSpeed);
    CHECK(state.jogWeight == doctest::Approx(jog));
    CHECK(state.cycles == doctest::Approx(3.0 / (1.0 + 3.0 * jog)).epsilon(0.02));
    CHECK(state.moveWeight == doctest::Approx(1.0).epsilon(1e-3));
    const double forward = state.cycles;
    Advance(state, At(65 / 64.0, 3.0F - 3.0F / 64.0F), rules);
    CHECK(state.cycles < forward);
    const double before = state.cycles;
    Advance(state, At(66 / 64.0, 20.0F), rules);
    CHECK(state.cycles == before);
    // Standing: the move eases out.
    for (int i = 67; i < 100; ++i) Advance(state, At(i / 64.0, 20.0F), rules);
    CHECK(state.moveWeight < 0.01);
}

TEST_CASE("PvP animation: a jump starts, flies and lands, each phase from its moment") {
    const AnimationRules rules = Rules();
    Locomotion state;
    Advance(state, At(0, 0), rules);
    Advance(state, At(1.0, 0, false), rules);
    CHECK(state.jump == JumpPhase::Start);
    Advance(state, At(1.05, 0, false), rules);
    CHECK(state.jump == JumpPhase::Start);
    CHECK(ProfileValuesOf(state, At(1.05, 0, false), rules).jumpStartProgress == doctest::Approx(0.5));
    Advance(state, At(1.11, 0, false), rules);
    CHECK(state.jump == JumpPhase::Airborne);
    // Each phase's clock keeps going, or holds at its end, once the phase is over (a clip fading out keeps its time).
    const ProfileValues flying = ProfileValuesOf(state, At(1.2, 0, false), rules);
    CHECK(flying.jumpAirSeconds == doctest::Approx(0.1));
    CHECK_MESSAGE(flying.jumpStartProgress == 1.0, "[pvp-profile-clocks-held] the start's clip at its end");
    Advance(state, At(1.5, 0, true), rules);
    CHECK(state.jump == JumpPhase::Land);
    const ProfileValues landing = ProfileValuesOf(state, At(1.55, 0, true), rules);
    CHECK(landing.jump == JumpPhase::Land);
    CHECK(landing.jumpLandProgress == doctest::Approx(0.5));
    CHECK_MESSAGE(landing.jumpAirSeconds == doctest::Approx(0.45), "[pvp-profile-clocks-held] the air's clip keeps going");
    Advance(state, At(1.61, 0, true), rules);
    CHECK(state.jump == JumpPhase::Grounded);
    CHECK_MESSAGE(ProfileValuesOf(state, At(1.7, 0, true), rules).jumpLandProgress == 1.0, "[pvp-profile-clocks-held] the landing's clip at its end");
}

TEST_CASE("PvP animation: an action's clock holds at its end once it is over, the reload's and the death's as the state kept them") {
    const AnimationRules rules = Rules();
    Locomotion state;
    AnimationInput input = At(10.0, 0);
    input.lifeSeconds = 5.0;
    input.shotSeconds = 9.0;
    input.hitSeconds = 9.5;
    input.hitPart = HitPart::Body;
    const ProfileValues over = ProfileValuesOf(state, input, rules);
    CHECK_FALSE(over.firing);
    CHECK(over.hit == ActionHit::None);
    CHECK_MESSAGE(over.shotProgress == 1.0, "[pvp-profile-clocks-held] the shot's clip at its end");
    CHECK_MESSAGE(over.hitProgress == 1.0, "[pvp-profile-clocks-held] the hit's clip at its end");
    // A reload: the input gives it while it lasts; once over, the state's.
    AnimationInput reloading = At(10.0, 0);
    reloading.lifeSeconds = 5.0;
    reloading.reloadStart = 9.0;
    reloading.reloadEnd = 11.0;
    Advance(state, reloading, rules);
    AnimationInput after = At(10.5, 0);
    after.lifeSeconds = 5.0;
    const ProfileValues done = ProfileValuesOf(state, after, rules);
    CHECK_FALSE(done.reloading);
    CHECK_MESSAGE(done.reloadProgress == doctest::Approx(0.75), "[pvp-profile-clocks-held] the reload's clip keeps its time");
    after.seconds = 12.0;
    CHECK(ProfileValuesOf(state, after, rules).reloadProgress == 1.0);
    // An action of an earlier life: 0.
    after.lifeSeconds = 11.5;
    CHECK(ProfileValuesOf(state, after, rules).reloadProgress == 0.0);
    // The death: dead, from this death; alive again, from the last the state kept.
    AnimationInput dead = At(13.0, 0);
    dead.dead = true;
    dead.lifeSeconds = 12.5;
    CHECK(ProfileValuesOf(state, dead, rules).deathSeconds == doctest::Approx(0.5));
    Advance(state, dead, rules);
    AnimationInput again = At(16.0, 0);
    again.lifeSeconds = 15.0;
    CHECK_MESSAGE(ProfileValuesOf(state, again, rules).deathSeconds == doctest::Approx(3.5), "[pvp-profile-clocks-held] the death's clip keeps its time");
}

TEST_CASE("PvP animation: each action of this life while it lasts, with its progress; the death; the aim") {
    const AnimationRules rules = Rules();
    Locomotion state;
    AnimationInput input = At(10.0, 0);
    input.lifeSeconds = 5.0;
    input.shotSeconds = 9.95;
    const ProfileValues shooting = ProfileValuesOf(state, input, rules);
    CHECK(shooting.firing);
    CHECK_FALSE(shooting.reloading);
    CHECK(shooting.hit == ActionHit::None);
    CHECK(shooting.shotProgress == doctest::Approx(0.05 / rules.shotSeconds));
    // Each on its own: a reload does not end the shot (which one shows is the profile's priorities).
    input.reloadStart = 9.5;
    input.reloadEnd = 11.0;
    const ProfileValues reloading = ProfileValuesOf(state, input, rules);
    CHECK(reloading.reloading);
    CHECK(reloading.reloadProgress == doctest::Approx(0.5 / 1.5));
    CHECK(reloading.firing);
    input.hitSeconds = 9.9;
    input.hitPart = HitPart::Head;
    const ProfileValues hit = ProfileValuesOf(state, input, rules);
    CHECK(hit.hit == ActionHit::Head);
    CHECK(hit.hitProgress == doctest::Approx(0.1 / rules.hitSeconds));
    CHECK(hit.reloading);
    input.hitPart = HitPart::Leg;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).hit == ActionHit::Body, "any part but the head plays the body's hit");
    // A hit or a reload of the last life does not play; nor a shot over, nor a reload of no time.
    input.lifeSeconds = 9.92;
    const ProfileValues lastLife = ProfileValuesOf(state, input, rules);
    CHECK(lastLife.hit == ActionHit::None);
    CHECK(lastLife.hitProgress == 0.0);
    CHECK_FALSE(lastLife.reloading);
    CHECK(lastLife.firing);
    input.seconds = 9.95 + rules.shotSeconds;
    CHECK_FALSE(ProfileValuesOf(state, input, rules).firing);
    input.seconds = 10.0;
    input.lifeSeconds = 5.0;
    input.reloadEnd = 9.5;
    CHECK_FALSE(ProfileValuesOf(state, input, rules).reloading);
    // The life's seconds; dead, the death's from 0.
    input.dead = true;
    input.lifeSeconds = 9.0;
    const ProfileValues dead = ProfileValuesOf(state, input, rules);
    CHECK(dead.dead);
    CHECK(dead.lifeSeconds == doctest::Approx(1.0));
    CHECK(dead.deathSeconds == doctest::Approx(1.0));
    input.lifeSeconds = 10.5;
    CHECK(ProfileValuesOf(state, input, rules).lifeSeconds == doctest::Approx(-0.5));
    CHECK(ProfileValuesOf(state, input, rules).deathSeconds == 0.0);
    AnimationInput aim = At(1.0, 0);
    aim.pitch = -rules.aimUpRadians / 2;
    CHECK(ProfileValuesOf(state, aim, rules).aim == doctest::Approx(-0.5));
    aim.pitch = rules.aimDownRadians * 2;
    CHECK(ProfileValuesOf(state, aim, rules).aim == 1.0F);
}

TEST_CASE("PvP animation: the gait's values are the locomotion's, the stance and the shot clip the input's") {
    const AnimationRules rules = Rules();
    Locomotion state;
    state.moveWeight = 0.75;
    state.jogWeight = 0.25;
    state.cycles = 3.5;
    AnimationInput input = At(10.0, 0);
    input.crouched = true;
    input.shotClip = 5;
    const ProfileValues values = ProfileValuesOf(state, input, rules);
    CHECK(values.move == 0.75F);
    CHECK(values.run == 0.25F);
    CHECK(values.gaitCycles == 3.5);
    CHECK(values.crouched);
    CHECK(values.shotClip == 5U);
    CHECK(values.jump == JumpPhase::Grounded);
}

TEST_CASE("PvP animation: a change of weapons lowers the upper body while the one in hand is put away and raises it while the next is taken out") {
    const AnimationRules rules = Rules();
    Locomotion state;
    AnimationInput input = At(10.0, 0);
    input.holding = 2;
    input.shotClip = 3;
    // No change: not lowered; the set and the shot clip carried as given.
    ProfileValues pose = ProfileValuesOf(state, input, rules);
    CHECK_MESSAGE(pose.lowered == 0.0F, "[pvp-lowered-none]");
    CHECK_MESSAGE(pose.holding == 2U, "[pvp-lowered-holding] the set is the input's");
    CHECK_MESSAGE(pose.shotClip == 3U, "[pvp-lowered-shot-clip]");
    // Put away from 9.8 to 10.2: halfway down at 10.0, all the way at its end (the next is then taken out).
    input.hideStart = 9.8;
    input.hideEnd = 10.2;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == doctest::Approx(0.5), "[pvp-lowered-hide] (now - start) / span");
    input.seconds = 9.9;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == doctest::Approx(0.25), "[pvp-lowered-hide]");
    input.seconds = 9.79;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == 0.0F, "[pvp-lowered-hide] not before it begins");
    input.seconds = 10.199;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered > 0.99F, "[pvp-lowered-hide] all but down just before its end");
    // Taken out from 10.2 to 11.0: all the way down at its start, up at its end.
    input.hideStart.reset();
    input.hideEnd.reset();
    input.drawStart = 10.2;
    input.drawEnd = 11.0;
    input.seconds = 10.2;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == doctest::Approx(1.0), "[pvp-lowered-draw] 1 - (now - start) / span");
    input.seconds = 10.6;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == doctest::Approx(0.5), "[pvp-lowered-draw] halfway up");
    input.seconds = 10.8;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == doctest::Approx(0.25), "[pvp-lowered-draw]");
    // A weapon put away in no time (hideStart == hideEnd): no division by zero, the taking out decides.
    input.hideStart = 10.2;
    input.hideEnd = 10.2;
    input.seconds = 10.2;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == doctest::Approx(1.0), "[pvp-lowered-no-hide-time]");
    input.hideStart.reset();
    input.hideEnd.reset();
    input.seconds = 11.0;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == 0.0F, "[pvp-lowered-draw] up once taken out");
    // A change again while the next is taken out: putting away outranks taking out.
    input.seconds = 10.6;
    input.hideStart = 10.5;
    input.hideEnd = 10.9;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == doctest::Approx(0.25), "[pvp-lowered-hide-first]");
    // Dead: still lowered as the change goes (the profile's death takes every other layer away:
    // world/AnimationProfileTests.cpp).
    input.dead = true;
    CHECK_MESSAGE(ProfileValuesOf(state, input, rules).lowered == doctest::Approx(0.25), "[pvp-lowered-dead]");
}

TEST_CASE("PvP animation: a shot plays for the span of what it holds") {
    AnimationRules rules = Rules();
    rules.shotSeconds = 0.2;
    rules.setShotSeconds = {0.2, 0.5};
    Locomotion state;
    AnimationInput input = At(10.0, 0);
    input.shotSeconds = 9.7;
    // 0.3 s after the shot: over for the set of 0.2 s, halfway for the set of 0.5 s.
    input.holding = 0;
    CHECK_FALSE(ProfileValuesOf(state, input, rules).firing);
    input.holding = 1;
    const ProfileValues shooting = ProfileValuesOf(state, input, rules);
    CHECK_MESSAGE(shooting.firing, "[pvp-set-shot-seconds] the set's span");
    CHECK_MESSAGE(shooting.shotProgress == doctest::Approx(0.6), "[pvp-set-shot-seconds] progress over the set's span");
    CHECK_MESSAGE(shooting.holding == 1U, "[pvp-set-shot-seconds] the set is the input's");
}

TEST_CASE("PvP animation: the animation set reads each role as a clip or an array of clips, in order; what it may not say is refused") {
    std::string error;
    const auto set = ParseAnimationSet(R"({"version": 2, "clips": {"idle": {"model_asset_id": "a", "clip": "I"},
        "shoot": [{"model_asset_id": "a", "clip": "S1"}, {"model_asset_id": "b", "clip": "S2"}]}})",
                                       error);
    REQUIRE_MESSAGE(set.has_value(), error);
    REQUIRE(set->size() == 2);
    CHECK_MESSAGE(((*set)[0] == RoleClips{"idle", {{"a", "I"}}}), "[pvp-animset-read]");
    CHECK_MESSAGE(((*set)[1] == RoleClips{"shoot", {{"a", "S1"}, {"b", "S2"}}}), "[pvp-animset-array]");
    const std::vector<std::pair<std::string, std::string>> refused = {
        {R"({"version": 1, "clips": {}})", "unsupported version"},
        {R"({"version": 2})", "missing member clips"},
        {R"({"version": 2, "clips": []})", "clips"},
        {R"({"version": 2, "clips": {"idle": []}})", "role 'idle' is an empty array"},
        {R"({"version": 2, "clips": {"idle": "I"}})", "role 'idle'"},
        {R"({"version": 2, "clips": {"idle": {"clip": "I"}}})", "missing member model_asset_id"},
        {R"({"version": 2, "clips": {"idle": {"model_asset_id": "a"}}})", "missing member clip"},
    };
    for (const auto& [text, named] : refused) {
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(ParseAnimationSet(text, error).has_value(), "[pvp-animset-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-animset-refused] " << error << " names " << named);
    }
}
