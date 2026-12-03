// The player's animation rules (sim/PlayerAnimation.hpp): the gait walks cycles at the speed, backward counts down,
// a teleport is not walked, the move eases in, the jump runs its phases, and the actions of a life are chosen in
// their order (death over everything, a hit over a reload over a shot), the aim between up and down, the lowered pose
// of a change of weapons, each set's shot span, and the animation set's file.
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
    Advance(state, At(1.11, 0, false), rules);
    CHECK(state.jump == JumpPhase::Airborne);
    Advance(state, At(1.5, 0, true), rules);
    CHECK(state.jump == JumpPhase::Land);
    const ActionPose landing = ResolveActions(state, At(1.55, 0, true), rules);
    CHECK(landing.lower == LowerClip::JumpLand);
    CHECK(landing.lowerSeconds == doctest::Approx(0.5));
    Advance(state, At(1.61, 0, true), rules);
    CHECK(state.jump == JumpPhase::Grounded);
}

TEST_CASE("PvP animation: death over everything, a hit over a reload over a shot, only of this life; the aim") {
    const AnimationRules rules = Rules();
    Locomotion state;
    AnimationInput input = At(10.0, 0);
    input.lifeSeconds = 5.0;
    input.shotSeconds = 9.95;
    CHECK(ResolveActions(state, input, rules).upper == UpperClip::Shoot);
    input.reloadStart = 9.5;
    input.reloadEnd = 11.0;
    const ActionPose reloading = ResolveActions(state, input, rules);
    CHECK(reloading.upper == UpperClip::Reload);
    CHECK(reloading.upperProgress == doctest::Approx(0.5 / 1.5));
    input.hitSeconds = 9.9;
    input.hitPart = HitPart::Head;
    CHECK(ResolveActions(state, input, rules).upper == UpperClip::HitHead);
    // A hit of the last life does not play.
    input.lifeSeconds = 9.92;
    CHECK(ResolveActions(state, input, rules).upper == UpperClip::Shoot);
    input.dead = true;
    input.lifeSeconds = 9.0;
    const ActionPose dead = ResolveActions(state, input, rules);
    CHECK(dead.lower == LowerClip::Death);
    CHECK(dead.lowerSeconds == doctest::Approx(1.0));
    AnimationInput aim = At(1.0, 0);
    aim.pitch = -rules.aimUpRadians / 2;
    CHECK(ResolveActions(state, aim, rules).aim == doctest::Approx(-0.5));
    aim.pitch = rules.aimDownRadians * 2;
    CHECK(ResolveActions(state, aim, rules).aim == 1.0F);
}

TEST_CASE("PvP animation: a change of weapons lowers the upper body while the one in hand is put away and raises it while the next is taken out") {
    const AnimationRules rules = Rules();
    Locomotion state;
    AnimationInput input = At(10.0, 0);
    input.holding = 2;
    input.shotClip = 3;
    // No change: not lowered; the set and the shot clip carried as given.
    ActionPose pose = ResolveActions(state, input, rules);
    CHECK_MESSAGE(pose.lowered == 0.0F, "[pvp-lowered-none]");
    CHECK_MESSAGE(pose.holding == 2U, "[pvp-lowered-holding] the set is the input's");
    CHECK_MESSAGE(pose.shotClip == 3U, "[pvp-lowered-shot-clip]");
    // Put away from 9.8 to 10.2: halfway down at 10.0, all the way at its end (the next is then taken out).
    input.hideStart = 9.8;
    input.hideEnd = 10.2;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == doctest::Approx(0.5), "[pvp-lowered-hide] (now - start) / span");
    input.seconds = 9.9;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == doctest::Approx(0.25), "[pvp-lowered-hide]");
    input.seconds = 9.79;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == 0.0F, "[pvp-lowered-hide] not before it begins");
    input.seconds = 10.199;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered > 0.99F, "[pvp-lowered-hide] all but down just before its end");
    // Taken out from 10.2 to 11.0: all the way down at its start, up at its end.
    input.hideStart.reset();
    input.hideEnd.reset();
    input.drawStart = 10.2;
    input.drawEnd = 11.0;
    input.seconds = 10.2;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == doctest::Approx(1.0), "[pvp-lowered-draw] 1 - (now - start) / span");
    input.seconds = 10.6;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == doctest::Approx(0.5), "[pvp-lowered-draw] halfway up");
    input.seconds = 10.8;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == doctest::Approx(0.25), "[pvp-lowered-draw]");
    // A weapon put away in no time (hideStart == hideEnd): no division by zero, the taking out decides.
    input.hideStart = 10.2;
    input.hideEnd = 10.2;
    input.seconds = 10.2;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == doctest::Approx(1.0), "[pvp-lowered-no-hide-time]");
    input.hideStart.reset();
    input.hideEnd.reset();
    input.seconds = 11.0;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == 0.0F, "[pvp-lowered-draw] up once taken out");
    // A change again while the next is taken out: putting away outranks taking out.
    input.seconds = 10.6;
    input.hideStart = 10.5;
    input.hideEnd = 10.9;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == doctest::Approx(0.25), "[pvp-lowered-hide-first]");
    // Dead: the death owns the body.
    input.dead = true;
    CHECK_MESSAGE(ResolveActions(state, input, rules).lowered == 0.0F, "[pvp-lowered-dead]");
}

TEST_CASE("PvP animation: a shot plays for its set's span; rules without sets play the presentation's") {
    AnimationRules rules = Rules();
    rules.shotSeconds = 0.2;
    rules.setShotSeconds = {0.2, 0.5};
    Locomotion state;
    AnimationInput input = At(10.0, 0);
    input.shotSeconds = 9.7;
    // 0.3 s after the shot: over for the set of 0.2 s, halfway for the set of 0.5 s.
    input.holding = 0;
    CHECK(ResolveActions(state, input, rules).upper == UpperClip::Aim);
    input.holding = 1;
    const ActionPose shooting = ResolveActions(state, input, rules);
    CHECK_MESSAGE(shooting.upper == UpperClip::Shoot, "[pvp-set-shot-seconds] the set's span");
    CHECK_MESSAGE(shooting.upperProgress == doctest::Approx(0.6), "[pvp-set-shot-seconds] progress over the set's span");
    rules.setShotSeconds.clear();
    rules.shotSeconds = 0.5;
    input.holding = 0;
    CHECK_MESSAGE(ResolveActions(state, input, rules).upper == UpperClip::Shoot, "[pvp-set-shot-seconds] no sets: shotSeconds");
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
