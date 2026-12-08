#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "AnimationModelSupport.hpp"
#include "AssertTestSupport.hpp"
#include "engine/math/linear/Matrix4.hpp"

// Evaluate (animation.zh-Hant.md section 7.3) on the eight-node skeleton: a single clip, masks and their soft edges,
// profiles that replace a rule, the weights of fading rules whose masks overlap in part or not at all, a sweep of
// switches in model space, per-property contributions, additive entries, layer weights, 1D blends, and two entities
// on one pool.

using namespace GYO::Test::AnimationModel;

namespace {

const Mth::Vec3 kX{1.0F, 0.0F, 0.0F};
const Mth::Vec3 kY{0.0F, 1.0F, 0.0F};
const Mth::Vec3 kZ{0.0F, 0.0F, 1.0F};
const std::string kLoop = R"({"mode":"seconds","clock":"life","wrap":"loop"})";
const std::string kClamp = R"({"mode":"seconds","clock":"life","wrap":"clamp"})";

Pool MakePool() {
    Pool pool;
    // A loop: each track swings out and back, its last key equal to its first.
    std::vector<M::Track> walk{Moving(kPelvis, {0.0F, 1.0F, 0.0F}, {0.0F, 1.1F, 0.0F}, 0.5F), Turning(kLegL, kX, -30.0F, 30.0F, 0.5F),
                               Turning(kLegR, kX, 30.0F, -30.0F, 0.5F), Turning(kSpine, kY, -10.0F, 10.0F, 0.5F),
                               Turning(kHead, kX, 0.0F, 20.0F, 0.5F), Turning(kHandL, kZ, 0.0F, 40.0F, 0.5F),
                               Turning(kHandR, kZ, 0.0F, -40.0F, 0.5F)};
    for (M::Track& track : walk) {
        for (auto* keys : {&track.translation.times, &track.rotation.times}) {
            if (!keys->empty()) keys->push_back(1.0F);
        }
        if (!track.translation.values.empty()) track.translation.values.push_back(track.translation.values.front());
        if (!track.rotation.values.empty()) track.rotation.values.push_back(track.rotation.values.front());
    }
    pool.clips.push_back(Clip("Walk", 1.0F, std::move(walk)));
    M::Track reloadHand = Turning(kHandL, kZ, 10.0F, 80.0F, 2.0F);
    reloadHand.translation = Moving(kHandL, {0.3F, 0.3F, 0.0F}, {0.1F, 0.5F, 0.2F}, 2.0F).translation;
    pool.clips.push_back(Clip("Reload", 2.0F,
                              {Turning(kSpine, kX, 0.0F, 30.0F, 2.0F), Turning(kHead, kY, 0.0F, -30.0F, 2.0F), reloadHand,
                               Turning(kHandR, kX, 0.0F, 90.0F, 2.0F)}));
    pool.clips.push_back(Clip("AdsWalk", 1.0F,
                              {Moving(kPelvis, {0.0F, 0.9F, 0.0F}, {0.0F, 0.95F, 0.0F}, 1.0F), Turning(kLegL, kX, -20.0F, 20.0F, 1.0F),
                               Turning(kLegR, kX, 20.0F, -20.0F, 1.0F), Turning(kSpine, kX, 25.0F, 25.0F, 1.0F),
                               Turning(kHead, kX, -15.0F, -15.0F, 1.0F), Turning(kHandL, kZ, 60.0F, 60.0F, 1.0F),
                               Turning(kHandR, kZ, -60.0F, -60.0F, 1.0F)}));
    pool.clips.push_back(Clip("Aim", 1.0F,
                              {Turning(kSpine, kX, 15.0F, 15.0F, 1.0F), Turning(kHead, kX, -10.0F, -10.0F, 1.0F),
                               Turning(kHandL, kZ, 20.0F, 20.0F, 1.0F), Turning(kHandR, kZ, -20.0F, -20.0F, 1.0F)}));
    pool.clips.push_back(Pose("Base", 10.0F, 4.0F));
    pool.clips.push_back(Pose("ActOld", 40.0F, -7.0F));
    pool.clips.push_back(Pose("ActNew", -35.0F, 9.0F));
    pool.clips.push_back(Pose("Crouch", 25.0F, 3.0F));
    pool.clips.push_back(Pose("Pistol", -20.0F, 5.0F));
    pool.clips.push_back(Clip("SpineMove", 1.0F,
                              {Moving(kSpine, {0.0F, 0.2F, 0.0F}, {0.0F, 0.3F, 0.1F}, 1.0F), Turning(kLegL, kX, 0.0F, 45.0F, 1.0F)}));
    pool.clips.push_back(Clip("SpineTurn", 1.0F, {Turning(kSpine, kZ, -20.0F, 50.0F, 1.0F)}));
    pool.clips.push_back(Clip("Lean", 1.0F, {Turning(kSpine, kZ, 0.0F, 20.0F, 1.0F), Turning(kHead, kZ, 0.0F, -10.0F, 1.0F)}));
    pool.clips.push_back(Clip("Hunch", 1.0F, {Turning(kSpine, kX, 0.0F, 60.0F, 1.0F)}));
    pool.clips.push_back(Clip("Rise", 1.0F, {Moving(kSpine, {0.0F, 0.2F, 0.0F}, {0.0F, 0.6F, 0.0F}, 1.0F)}));
    return pool;
}

const Pool& ThePool() {
    static const Pool pool = MakePool();
    return pool;
}

std::uint8_t KeyedBits(const M::AnimationClip& clip, const std::uint32_t node) {
    for (const M::Track& track : clip.tracks) {
        if (track.node != node) continue;
        return static_cast<std::uint8_t>((track.translation.Empty() ? 0 : 1) | (track.rotation.Empty() ? 0 : 2) | (track.scale.Empty() ? 0 : 4));
    }
    return 0;
}

// below with the properties the clip has keys for replaced by its sample, on the given nodes: a layer over another at
// full weight.
std::vector<M::LocalTransform> Over(std::vector<M::LocalTransform> below, const M::AnimationClip& clip,
                                    const std::vector<M::LocalTransform>& sample, std::initializer_list<Bone> nodes) {
    for (const Bone node : nodes) {
        const std::uint8_t keyed = KeyedBits(clip, node);
        if (keyed & 1) below[node].translation = sample[node].translation;
        if (keyed & 2) below[node].rotation = sample[node].rotation;
        if (keyed & 4) below[node].scale = sample[node].scale;
    }
    return below;
}

void CheckSame(const std::vector<M::LocalTransform>& pose, const std::vector<M::LocalTransform>& expected) {
    REQUIRE(pose.size() == expected.size());
    for (std::size_t i = 0; i < pose.size(); ++i) {
        INFO("node " << Skeleton()[i].name);
        CHECK(SameBits(pose[i], expected[i]));
    }
}

const std::initializer_list<Bone> kUpper{kSpine, kHead, kHandL, kHandR};

} // namespace

TEST_CASE("Evaluate of one layer with one rule is the clip's sample, bit for bit, at many times (scene 1)") {
    const std::string text = ProfileText("", R"({"name":"base","required":true})",
                                         R"({"id":"base.walk","layer":"base","source":)" + Source("Walk", kLoop) + "}");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    for (const double t : {0.0, 0.13, 0.5, 0.77, 1.0, 1.3, 2.9}) {
        INFO("t " << t);
        input.Clock("life", t);
        // The loop is taken off while the time is a double (Walk lasts 1 s).
        CheckSame(rig.Step(input.At(t)), Sampled(ThePool().Named("Walk"), static_cast<float>(std::fmod(t, 1.0)), Mth::TimeWrap::Loop));
    }
}

TEST_CASE("Evaluate of a looping clip on a clock that has run for days: the pose of the clock's place in the loop") {
    const std::string text = ProfileText("", R"({"name":"base","required":true})",
                                         R"({"id":"base.walk","layer":"base","source":)" + Source("Walk", kLoop) + "}");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    // Three days and 0.3 s: as a float the clock is 259200.296875, 3 ms off, where Walk turns a leg 0.4 degrees.
    const double t = 3.0 * 86400.0 + 0.3;
    input.Clock("life", t);
    const auto pose = rig.Step(input.At(t));
    const auto expected = Sampled(ThePool().Named("Walk"), 0.3F, Mth::TimeWrap::Loop);
    for (std::size_t i = 0; i < pose.size(); ++i) {
        INFO("node " << i);
        CHECK(Near(pose[i].translation, expected[i].translation));
        CHECK(Near(pose[i].rotation, expected[i].rotation));
    }
}

TEST_CASE("Evaluate samples a normalized time at that fraction of the clip's duration") {
    const std::string text = ProfileText("", R"({"name":"base","required":true})",
                                         R"({"id":"base.reload","layer":"base","source":)" + Source("Reload", R"({"mode":"still","at":0.5})") + "}");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    CheckSame(rig.Step(input.At(0.0)), Sampled(ThePool().Named("Reload"), 1.0F));
}

TEST_CASE("Evaluate with a masked override: the mask's nodes take its clip, the others the layer below, a soft edge mixes (scene 2)") {
    const auto profile = [](const std::string& mask) {
        return ProfileText(R"({"name":"act","values":["none","reload"]})",
                           R"({"name":"base","required":true},{"name":"action","mask":")" + mask + R"("})",
                           R"({"id":"base.walk","layer":"base","source":)" + Source("Walk", kLoop) +
                               R"(},{"id":"action.reload","layer":"action","when":{"act":"reload"},"source":)" + Source("Reload", kClamp) + "}");
    };
    const M::AnimationClip& walk = ThePool().Named("Walk");
    const M::AnimationClip& reload = ThePool().Named("Reload");
    SUBCASE("hard mask") {
        Rig rig(ThePool(), profile("UpperBody"));
        Input input(rig.profile);
        input.Set("act", "reload");
        for (const double t : {0.0, 0.4, 0.9, 1.7}) {
            INFO("t " << t);
            input.Clock("life", t);
            const auto below = Sampled(walk, static_cast<float>(std::fmod(t, 1.0)), Mth::TimeWrap::Loop);
            CheckSame(rig.Step(input.At(t)), Over(below, reload, Sampled(reload, static_cast<float>(t)), kUpper));
        }
        // No rule on the layer: the walk alone.
        Input none(rig.profile);
        none.Clock("life", 0.4);
        CheckSame(rig.Step(none.At(0.4)), Sampled(walk, 0.4F, Mth::TimeWrap::Loop));
    }
    SUBCASE("soft edge: the spine at 0.5") {
        Rig rig(ThePool(), profile("SoftUpper"));
        Input input(rig.profile);
        input.Set("act", "reload").Clock("life", 0.9);
        const auto below = Sampled(walk, 0.9F, Mth::TimeWrap::Loop);
        const auto top = Sampled(reload, 0.9F);
        auto expected = Over(below, reload, top, {kHead, kHandL, kHandR});
        expected[kSpine].rotation = Mth::Slerp(below[kSpine].rotation, top[kSpine].rotation, 0.5F);
        CheckSame(rig.Step(input.At(0.9)), expected);
    }
}

TEST_CASE("Evaluate of two profiles in one binary: the one with an ADS walk replaces the base and takes the aim layer away, the reload stays (scene 3)") {
    const std::string layers = R"({"name":"base","required":true},{"name":"aim","mask":"UpperBody"},{"name":"action","mask":"RightHand"})";
    const std::string rules = R"({"id":"base.walk","layer":"base","source":)" + Source("Walk", kLoop) +
                              R"(},{"id":"aim.hold","layer":"aim","source":)" + Source("Aim") +
                              R"(},{"id":"action.reload","layer":"action","when":{"act":"reload"},"source":)" + Source("Reload", kClamp) + "}";
    const std::string ads = R"(,{"id":"base.ads","layer":"base","when":{"ads":"yes"},"priority":10,"suppresses":["aim"],"source":)" +
                            Source("AdsWalk", kLoop) + "}";
    const std::string dimensions = R"({"name":"ads","values":["no","yes"]},{"name":"act","values":["none","reload"]})";
    Rig without(ThePool(), ProfileText(dimensions, layers, rules));
    Rig with(ThePool(), ProfileText(dimensions, layers, rules + ads));
    const float t = 0.6F;
    const auto reload = Sampled(ThePool().Named("Reload"), t);
    Input a(without.profile);
    a.Set("ads", "yes").Set("act", "reload").Clock("life", t);
    Input b(with.profile);
    b.Set("ads", "yes").Set("act", "reload").Clock("life", t);
    const auto walk = Sampled(ThePool().Named("Walk"), t, Mth::TimeWrap::Loop);
    const auto aimed = Over(walk, ThePool().Named("Aim"), Sampled(ThePool().Named("Aim"), 0.0F), kUpper);
    CheckSame(without.Step(a.At(t)), Over(aimed, ThePool().Named("Reload"), reload, {kHandR}));
    const auto adsWalk = Sampled(ThePool().Named("AdsWalk"), t, Mth::TimeWrap::Loop);
    CheckSame(with.Step(b.At(t)), Over(adsWalk, ThePool().Named("Reload"), reload, {kHandR}));
}

// The fading rules' masks: old A, new B, the new one faded in to alpha (section 2.6 of the declaration).
TEST_CASE("Evaluate while a rule fades into one of another mask: per bone W is 1, 1 - alpha, alpha or 0 (masks overlapping in part, and not at all)") {
    struct Case final {
        const char* oldMask;
        std::vector<Bone> both, onlyOld, onlyNew, neither;
    };
    const std::array<Case, 2> cases{{
        {"RightSide", {kHandR}, {kLegR}, {kSpine, kHead, kHandL}, {kRoot, kPelvis, kLegL}},
        {"Legs", {}, {kLegL, kLegR}, {kSpine, kHead, kHandL, kHandR}, {kRoot, kPelvis}},
    }};
    for (const Case& c : cases) {
        CAPTURE(c.oldMask);
        const std::string text = ProfileText(R"({"name":"act","values":["none","old","new"]})",
                                             R"({"name":"base","required":true},{"name":"action","fade_seconds":0.1})",
                                             R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
                                                 R"(},{"id":"action.old","layer":"action","when":{"act":"old"},"mask":")" + c.oldMask +
                                                 R"(","source":)" + Source("ActOld") +
                                                 R"(},{"id":"action.new","layer":"action","when":{"act":"new"},"mask":"UpperBody","source":)" +
                                                 Source("ActNew") + "}");
        const auto base = Sampled(ThePool().Named("Base"), 0.0F);
        const auto old = Sampled(ThePool().Named("ActOld"), 0.0F);
        const auto next = Sampled(ThePool().Named("ActNew"), 0.0F);
        for (const float alpha : {0.25F, 0.5F, 0.75F}) {
            CAPTURE(alpha);
            Rig rig(ThePool(), text);
            Input input(rig.profile);
            input.Set("act", "old");
            rig.Step(input.At(0.0));
            input.Set("act", "new");
            rig.Step(input.At(1.0));
            const auto& pose = rig.Step(input.At(1.0 + 0.1 * alpha));
            for (const Bone i : c.both) {
                CAPTURE(i);
                CHECK(Near(pose[i].rotation, Mth::Slerp(old[i].rotation, next[i].rotation, alpha)));
            }
            for (const Bone i : c.onlyOld) {
                CAPTURE(i);
                CHECK(Near(pose[i].rotation, Mth::Slerp(base[i].rotation, old[i].rotation, 1.0F - alpha)));
            }
            for (const Bone i : c.onlyNew) {
                CAPTURE(i);
                CHECK(Near(pose[i].rotation, Mth::Slerp(base[i].rotation, next[i].rotation, alpha)));
            }
            for (const Bone i : c.neither) {
                CAPTURE(i);
                CHECK(SameBits(pose[i], base[i]));
            }
            // The poses key rotations only: every translation and scale is the layer below's.
            for (std::uint32_t i = 0; i < kBoneCount; ++i) {
                CHECK(SameBits(pose[i].translation, base[i].translation));
                CHECK(SameBits(pose[i].scale, base[i].scale));
            }
        }
    }
}

TEST_CASE("Evaluate while a rule fades into one of another mask with soft edges: the layer's contributors mixed by their share, onto the layer below by W") {
    // Old SoftUpper (the spine at 0.5), new UpperBody: on the spine W = 0.5 (1 - alpha) + alpha, below 1.
    const std::string text = ProfileText(R"({"name":"act","values":["none","old","new"]})",
                                         R"({"name":"base","required":true},{"name":"action","fade_seconds":0.1})",
                                         R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
                                             R"(},{"id":"action.old","layer":"action","when":{"act":"old"},"mask":"SoftUpper","source":)" +
                                             Source("ActOld") +
                                             R"(},{"id":"action.new","layer":"action","when":{"act":"new"},"mask":"UpperBody","source":)" +
                                             Source("ActNew") + "}");
    const auto base = Sampled(ThePool().Named("Base"), 0.0F);
    const auto old = Sampled(ThePool().Named("ActOld"), 0.0F);
    const auto next = Sampled(ThePool().Named("ActNew"), 0.0F);
    const float alpha = 0.5F;
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    input.Set("act", "old");
    rig.Step(input.At(0.0));
    input.Set("act", "new");
    rig.Step(input.At(1.0));
    const auto& pose = rig.Step(input.At(1.0 + 0.1 * alpha));
    const float fromOld = 0.5F * (1.0F - alpha);
    const float total = fromOld + alpha;
    const Mth::Quaternion mixed = Mth::Slerp(old[kSpine].rotation, next[kSpine].rotation, alpha / total);
    CHECK(Near(pose[kSpine].rotation, Mth::Slerp(base[kSpine].rotation, mixed, total)));
    CHECK(Near(pose[kHead].rotation, Mth::Slerp(old[kHead].rotation, next[kHead].rotation, alpha)));
}

TEST_CASE("Evaluate of a plan written by hand whose weights add up past 1: the layer's contributors mixed, onto the layer below by its weight alone") {
    const std::string text = ProfileText(R"({"name":"act","values":["none","old","new"]})",
                                         R"({"name":"base","required":true},{"name":"action"})",
                                         R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
                                             R"(},{"id":"action.old","layer":"action","when":{"act":"old"},"source":)" + Source("ActOld") +
                                             R"(},{"id":"action.new","layer":"action","when":{"act":"new"},"source":)" + Source("ActNew") + "}");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    input.Set("act", "new");
    A::Resolve(rig.profile, input.At(0.0), rig.fades, rig.plan);
    // The plan is plain data an author may fill: the action layer given the old rule and the new one at weight 1 each.
    A::PlanLayer& action = rig.plan.layers[1];
    REQUIRE(action.count == 1);
    A::PlanEntry second = action.slots[0];
    A::PlanEntry first = second;
    first.rule = *A::FindRule(rig.profile, "action.old");
    first.samples[0].clip = rig.profile.rules[first.rule].source.clips.front();
    first.weight = second.weight = 1.0F;
    action.slots[0] = first;
    action.slots[1] = second;
    action.count = 2;
    action.weight = 0.4F;
    AM::Evaluate(rig.binding, ThePool().clips, rig.plan, rig.skeleton, rig.pose, rig.scratch);
    const auto base = Sampled(ThePool().Named("Base"), 0.0F);
    const auto old = Sampled(ThePool().Named("ActOld"), 0.0F);
    const auto next = Sampled(ThePool().Named("ActNew"), 0.0F);
    for (std::uint32_t i = 0; i < kBoneCount; ++i) {
        CAPTURE(i);
        CHECK(Near(rig.pose[i].rotation, Mth::Slerp(base[i].rotation, Mth::Slerp(old[i].rotation, next[i].rotation, 0.5F), 0.4F)));
    }
}

namespace {

// One step's pose in model space: each node's position and rotation (scale is 1 throughout the sweep).
struct ModelPose final {
    std::array<Mth::Vec3, kBoneCount> at{};
    std::array<std::array<float, 9>, kBoneCount> turn{};
};

ModelPose InModelSpace(const std::vector<M::LocalTransform>& local) {
    const std::vector<M::Node> skeleton = Skeleton();
    std::vector<Mth::Matrix4> world(kBoneCount);
    M::ComputeModelSpace(skeleton, local, world);
    ModelPose pose;
    for (std::uint32_t i = 0; i < kBoneCount; ++i) {
        const auto& v = world[i].values;
        pose.at[i] = {v[12], v[13], v[14]};
        pose.turn[i] = {v[0], v[1], v[2], v[4], v[5], v[6], v[8], v[9], v[10]};
    }
    return pose;
}

// The angle between two rotation matrices: acos((trace(Ra^T Rb) - 1) / 2).
float Angle(const std::array<float, 9>& a, const std::array<float, 9>& b) {
    float trace = 0.0F;
    for (std::size_t k = 0; k < 9; ++k) trace += a[k] * b[k];
    return std::acos(std::clamp((trace - 1.0F) / 2.0F, -1.0F, 1.0F));
}

// The input of the sweep at each time: switches of the base rule, the action rule appearing, changing mask and
// leaving, and the equipment, some at once and some within a fade.
struct Config final {
    std::string act = "none";
    std::string stance = "stand";
    std::string equipment = "unarmed";
    [[nodiscard]] friend bool operator==(const Config&, const Config&) = default;
};

Config ScheduleAt(const double t) {
    Config c;
    if (t >= 0.5 && t < 1.0) c.act = "old";
    if (t >= 1.0 && t < 1.05) c.act = "new";
    if (t >= 1.05 && t < 1.6) c.act = "old";
    if (t >= 2.0 && t < 2.5) c.stance = "crouch";
    if (t >= 2.1 && t < 2.5) c.act = "new";
    if (t >= 3.0 && t < 3.5) c.equipment = "pistol";
    if (t >= 3.05 && t < 3.5) c.act = "old";
    if (t >= 4.0 && t < 5.0) {
        c.stance = "crouch";
        c.act = "new";
    }
    return c;
}

std::string SweepProfile(const std::string& oldMask, const double baseFade, const double actionFade) {
    return ProfileText(
        R"({"name":"act","values":["none","old","new"]},{"name":"stance","values":["stand","crouch"]},{"name":"equipment","values":["unarmed","pistol"]})",
        R"({"name":"base","required":true,"fade_seconds":)" + std::to_string(baseFade) + R"(},{"name":"action","fade_seconds":)" +
            std::to_string(actionFade) + "}",
        R"({"id":"base.walk","layer":"base","source":)" + Source("Walk", kLoop) +
            R"(},{"id":"base.crouch","layer":"base","when":{"stance":"crouch"},"source":)" + Source("Crouch") +
            R"(},{"id":"base.pistol","layer":"base","when":{"equipment":"pistol"},"priority":5,"source":)" + Source("Pistol") +
            R"(},{"id":"action.old","layer":"action","when":{"act":"old"},"mask":")" + oldMask + R"(","source":)" + Source("ActOld") +
            R"(},{"id":"action.new","layer":"action","when":{"act":"new"},"mask":"UpperBody","source":)" + Source("ActNew") + "}");
}

constexpr double kStep = 1.0 / 240.0;
constexpr int kSteps = 6 * 240;
constexpr double kLongestFade = 0.2;
constexpr double kShortestFade = 0.1;

double TimeOf(const int step) { return step * kStep; }

// The sweep's poses, the input at each step from config (the schedule, or one input held throughout).
template <class ConfigAt>
std::vector<ModelPose> Sweep(const std::string& text, ConfigAt config) {
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    std::vector<ModelPose> poses;
    for (int s = 0; s < kSteps; ++s) {
        const double t = TimeOf(s);
        const Config c = config(t);
        input.Set("act", c.act).Set("stance", c.stance).Set("equipment", c.equipment).Clock("life", t);
        poses.push_back(InModelSpace(rig.Step(input.At(t))));
    }
    return poses;
}

using Bound = std::vector<std::array<std::array<float, 2>, kBoneCount>>;  // per step, per node: move, turn

// The most each node may move and turn at each step of the schedule: an empirical bound, not a proof. The inputs that
// step can be fading between are those of the last kLongestFade seconds; with each of them held throughout (no
// switch), its own largest step is the clips' speed, and its pose at this time is where a fade goes from or to. A
// switch moves weight at step / its fade time from the old rule to the new (one transfer, not two); this schedule
// overlaps at most two action switches (1.0 and 1.05 s) with a base switch, step / 0.1 x 2 + step / 0.2 = 2.5 x
// step / 0.1 in all. So: 1.5 x the largest of those speeds plus 4 x step / kShortestFade x the largest distance
// between those poses, about 1.6 times the 2.5, the margin for slerp along a chain moving farther than the chord the
// distance measures. Where no switch is near, that is the clips' speed alone.
Bound BoundOf(const std::string& oldMask) {
    const std::string text = SweepProfile(oldMask, kLongestFade, kShortestFade);
    std::vector<Config> configs;
    for (int s = 0; s < kSteps; ++s) {
        const Config c = ScheduleAt(TimeOf(s));
        if (std::find(configs.begin(), configs.end(), c) == configs.end()) configs.push_back(c);
    }
    std::vector<std::vector<ModelPose>> held;
    std::vector<std::array<std::array<float, 2>, kBoneCount>> speed;
    for (const Config& c : configs) {
        held.push_back(Sweep(text, [&c](double) { return c; }));
        std::array<std::array<float, 2>, kBoneCount> fastest{};
        for (int s = 1; s < kSteps; ++s) {
            for (std::uint32_t i = 0; i < kBoneCount; ++i) {
                fastest[i][0] = std::max(fastest[i][0], Mth::Distance(held.back()[s].at[i], held.back()[s - 1].at[i]));
                fastest[i][1] = std::max(fastest[i][1], Angle(held.back()[s].turn[i], held.back()[s - 1].turn[i]));
            }
        }
        speed.push_back(fastest);
    }
    const auto indexOf = [&](const Config& c) {
        return static_cast<std::size_t>(std::find(configs.begin(), configs.end(), c) - configs.begin());
    };
    const float share = static_cast<float>(4.0 * kStep / kShortestFade);
    const int window = static_cast<int>(std::ceil(kLongestFade / kStep)) + 2;
    Bound bound(kSteps);
    for (int s = 1; s < kSteps; ++s) {
        std::vector<std::size_t> recent;
        for (int r = std::max(0, s - window); r <= s; ++r) {
            const std::size_t c = indexOf(ScheduleAt(TimeOf(r)));
            if (std::find(recent.begin(), recent.end(), c) == recent.end()) recent.push_back(c);
        }
        for (std::uint32_t i = 0; i < kBoneCount; ++i) {
            float move = 0.0F, turn = 0.0F, apart = 0.0F, angle = 0.0F;
            for (const std::size_t a : recent) {
                move = std::max(move, speed[a][i][0]);
                turn = std::max(turn, speed[a][i][1]);
                for (const std::size_t b : recent) {
                    apart = std::max(apart, Mth::Distance(held[a][s].at[i], held[b][s].at[i]));
                    angle = std::max(angle, Angle(held[a][s].turn[i], held[b][s].turn[i]));
                }
            }
            bound[s][i] = {1.5F * move + share * apart + 1e-5F, 1.5F * turn + share * angle + 1e-4F};
        }
    }
    return bound;
}

// The largest step over its bound, across nodes, among the steps from `from` to `to` (seconds): at most 1 where the
// sweep keeps the bound.
float WorstRatio(const std::vector<ModelPose>& poses, const Bound& bound, const double from = 0.0, const double to = 1e9) {
    float worst = 0.0F;
    for (int s = 1; s < kSteps; ++s) {
        if (TimeOf(s) < from || TimeOf(s) > to) continue;
        for (std::uint32_t i = 0; i < kBoneCount; ++i) {
            worst = std::max(worst, Mth::Distance(poses[s].at[i], poses[s - 1].at[i]) / bound[s][i][0]);
            worst = std::max(worst, Angle(poses[s].turn[i], poses[s - 1].turn[i]) / bound[s][i][1]);
        }
    }
    return worst;
}

} // namespace

TEST_CASE("Evaluate swept at 1/240 s through switches moves no node faster than its clips and its fades allow; without fades it jumps (scene 4)") {
    for (const std::string oldMask : {"RightSide", "Legs"}) {
        CAPTURE(oldMask);
        const Bound bound = BoundOf(oldMask);
        const float faded = WorstRatio(Sweep(SweepProfile(oldMask, kLongestFade, kShortestFade), ScheduleAt), bound);
        CHECK(faded <= 1.0F);
        // Negative control: with fade times of 0 the same sweep breaks the bound at every switch, those of the action
        // layer alone (appearing, changing mask, leaving) included.
        const std::vector<ModelPose> instant = Sweep(SweepProfile(oldMask, 0.0, 0.0), ScheduleAt);
        float least = 1e9F;
        int switches = 0;
        for (int s = 1; s < kSteps; ++s) {
            if (ScheduleAt(TimeOf(s)) == ScheduleAt(TimeOf(s - 1))) continue;
            ++switches;
            const double at = TimeOf(s);
            const float jump = WorstRatio(instant, bound, at, at);
            CAPTURE(at);
            CHECK(jump > 1.0F);
            least = std::min(least, jump);
        }
        CHECK(switches == 12);
        MESSAGE(oldMask << ": worst step over bound, faded " << faded << "; smallest jump over bound at a switch without fades " << least);
    }
}

TEST_CASE("Evaluate per property: an override clip of rotations only leaves the translations below it") {
    const std::string text = ProfileText("", R"({"name":"base","required":true},{"name":"upper","mask":"UpperBody"})",
                                         R"({"id":"base.move","layer":"base","source":)" + Source("SpineMove", kLoop) +
                                             R"(},{"id":"upper.turn","layer":"upper","source":)" + Source("SpineTurn", kLoop) + "}");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    input.Clock("life", 0.35);
    const auto below = Sampled(ThePool().Named("SpineMove"), 0.35F, Mth::TimeWrap::Loop);
    const auto turn = Sampled(ThePool().Named("SpineTurn"), 0.35F, Mth::TimeWrap::Loop);
    const auto& pose = rig.Step(input.At(0.35));
    CHECK(SameBits(pose[kSpine].translation, below[kSpine].translation));
    CHECK_FALSE(SameBits(pose[kSpine].translation, turn[kSpine].translation));
    CHECK(SameBits(pose[kSpine].rotation, turn[kSpine].rotation));
    CheckSame(pose, Over(below, ThePool().Named("SpineTurn"), turn, {kSpine}));
}

TEST_CASE("Evaluate of additive entries: each node by entry weight x mask x layer weight, a property without keys unchanged") {
    const std::string base = R"({"id":"base.move","layer":"base","source":)" + Source("SpineMove", kLoop) + "}";
    const auto profile = [&](const std::string& reference, const std::string& layer) {
        return ProfileText(R"({"name":"lean","values":["no","yes"]})", R"({"name":"base","required":true},)" + layer,
                           base + R"(,{"id":"add.lean","layer":"add","when":{"lean":"yes"},"reference":)" + reference +
                               R"(,"source":)" + Source("Lean", kLoop) + "}",
                           R"(["amount"])");
    };
    const auto below = Sampled(ThePool().Named("SpineMove"), 0.6F, Mth::TimeWrap::Loop);
    auto motion = Sampled(ThePool().Named("Lean"), 0.6F, Mth::TimeWrap::Loop);
    // Expected: ApplyAdditive with each untouched property's motion set to its reference.
    const auto expect = [&](const std::vector<M::LocalTransform>& reference, const std::vector<float>& weights) {
        std::vector<M::LocalTransform> m = motion;
        for (std::uint32_t i = 0; i < kBoneCount; ++i) {
            const std::uint8_t keyed = KeyedBits(ThePool().Named("Lean"), i);
            if (!(keyed & 1)) m[i].translation = reference[i].translation;
            if (!(keyed & 2)) m[i].rotation = reference[i].rotation;
            if (!(keyed & 4)) m[i].scale = reference[i].scale;
        }
        std::vector<M::LocalTransform> out(kBoneCount);
        M::ApplyAdditive(below, m, reference, weights, out);
        return out;
    };
    SUBCASE("baked reference, whole body, layer weight 1") {
        Rig rig(ThePool(), profile(R"("baked")", R"({"name":"add","blend":"additive"})"));
        Input input(rig.profile);
        input.Set("lean", "yes").Clock("life", 0.6);
        const auto& pose = rig.Step(input.At(0.6));
        CheckSame(pose, expect(std::vector<M::LocalTransform>(kBoneCount), std::vector<float>(kBoneCount, 1.0F)));
        // The lean keys no translation: the spine's stays the base's, its rest translation is not added.
        CHECK(SameBits(pose[kSpine].translation, below[kSpine].translation));
        CHECK(SameBits(pose[kHead].translation, below[kHead].translation));
    }
    SUBCASE("reference of another clip at a time") {
        Rig rig(ThePool(), profile(R"({"clip_at":{"library":"lib","clip":"Base","at":0}})", R"({"name":"add","blend":"additive"})"));
        Input input(rig.profile);
        input.Set("lean", "yes").Clock("life", 0.6);
        CheckSame(rig.Step(input.At(0.6)), expect(Sampled(ThePool().Named("Base"), 0.0F), std::vector<float>(kBoneCount, 1.0F)));
    }
    SUBCASE("reference of the same clip at 0, soft mask, layer weight 0.5") {
        Rig rig(ThePool(), profile(R"({"same_clip_at":0})", R"({"name":"add","blend":"additive","mask":"SoftUpper","weight":{"param":"amount"}})"));
        Input input(rig.profile);
        input.Set("lean", "yes").Param("amount", 0.5F).Clock("life", 0.6);
        std::vector<float> weights(kBoneCount, 0.0F);
        weights[kSpine] = 0.25F;
        weights[kHead] = weights[kHandL] = weights[kHandR] = 0.5F;
        const auto& pose = rig.Step(input.At(0.6));
        CheckSame(pose, expect(Sampled(ThePool().Named("Lean"), 0.0F), weights));
        CHECK(SameBits(pose[kSpine].translation, below[kSpine].translation));
        // A layer weight above 1 is held to 1.
        input.Param("amount", 1.7F);
        for (float& weight : weights) weight *= 2.0F;
        CheckSame(rig.Step(input.At(0.6)), expect(Sampled(ThePool().Named("Lean"), 0.0F), weights));
    }
}

TEST_CASE("Evaluate mixes a layer onto the layers below by its weight, held to 0..1") {
    const std::string text = ProfileText("", R"({"name":"base","required":true},{"name":"gait","weight":{"param":"move"}})",
                                         R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
                                             R"(},{"id":"gait.pose","layer":"gait","source":)" + Source("ActOld") + "}",
                                         R"(["move"])");
    const auto base = Sampled(ThePool().Named("Base"), 0.0F);
    const auto gait = Sampled(ThePool().Named("ActOld"), 0.0F);
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    input.Param("move", 0.3F);
    auto expected = base;
    for (std::uint32_t i = 0; i < kBoneCount; ++i) expected[i].rotation = Mth::Slerp(base[i].rotation, gait[i].rotation, 0.3F);
    CheckSame(rig.Step(input.At(0.0)), expected);
    input.Param("move", 1.7F);
    CheckSame(rig.Step(input.At(0.0)), Over(base, ThePool().Named("ActOld"), gait, {kRoot, kPelvis, kLegL, kLegR, kSpine, kHead, kHandL, kHandR}));
    for (const float weight : {0.0F, -0.4F}) {
        input.Param("move", weight);
        CheckSame(rig.Step(input.At(0.0)), base);
    }
}

TEST_CASE("Evaluate of a 1D blend: the two samples mixed, over the properties either clip has keys for") {
    const std::string text = ProfileText(
        "", R"({"name":"base","required":true},{"name":"upper","mask":"UpperBody"})",
        R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
            R"(},{"id":"upper.blend","layer":"upper","source":{"blend1d":{"param":"run","points":[{"at":0,"clip":{"library":"lib","clip":"Hunch"}},{"at":1,"clip":{"library":"lib","clip":"Rise"}}]},"time":{"mode":"phase","clock":"life"}}})",
        R"(["run"])");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    input.Param("run", 0.25F).Clock("life", 0.5);
    const auto base = Sampled(ThePool().Named("Base"), 0.0F);
    const auto& pose = rig.Step(input.At(0.5));
    REQUIRE(rig.plan.layers[1].Entries().size() == 1);
    REQUIRE(rig.plan.layers[1].Entries()[0].sampleCount == 2);
    // The phase clock is the normalized time: the samples are at time x duration (1 s).
    const auto hunch = Sampled(ThePool().Named("Hunch"), 0.5F);
    const auto rise = Sampled(ThePool().Named("Rise"), 0.5F);
    // Each property has keys in one clip only: as Bevy's blend node, the layer takes that clip's value, not mixed with
    // the other clip's rest value.
    CHECK(SameBits(pose[kSpine].translation, rise[kSpine].translation));
    CHECK(Near(pose[kSpine].rotation, hunch[kSpine].rotation));
    for (const Bone i : {kRoot, kPelvis, kLegL, kLegR, kHead, kHandL, kHandR}) CHECK(SameBits(pose[i], base[i]));
}

TEST_CASE("Evaluate of a 1D blend whose clips both have keys: their samples mixed by mix") {
    const std::string text = ProfileText(
        "", R"({"name":"base","required":true})",
        R"({"id":"base.blend","layer":"base","source":{"blend1d":{"param":"run","points":[{"at":0,"clip":{"library":"lib","clip":"Walk"}},{"at":1,"clip":{"library":"lib","clip":"AdsWalk"}}]},"time":{"mode":"phase","clock":"life"}}})",
        R"(["run"])");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    input.Param("run", 0.25F).Clock("life", 0.4);
    std::vector<M::LocalTransform> mixed(kBoneCount);
    M::Blend(Sampled(ThePool().Named("Walk"), 0.4F), Sampled(ThePool().Named("AdsWalk"), 0.4F), 0.25F, mixed);
    CheckSame(rig.Step(input.At(0.4)), mixed);
}

TEST_CASE("Evaluate of an additive 1D blend: a property one clip has no keys for adds nothing from that clip") {
    const auto profile = [](const std::string& reference) {
        return ProfileText("", R"({"name":"base","required":true},{"name":"add","blend":"additive"})",
                           R"({"id":"base.move","layer":"base","source":)" + Source("SpineMove", kLoop) +
                               R"(},{"id":"add.blend","layer":"add","reference":)" + reference +
                               R"(,"source":{"blend1d":{"param":"run","points":[{"at":0,"clip":{"library":"lib","clip":"Hunch"}},{"at":1,"clip":{"library":"lib","clip":"Rise"}}]},"time":{"mode":"phase","clock":"life"}}})",
                           R"(["run"])");
    };
    const auto below = Sampled(ThePool().Named("SpineMove"), 0.5F, Mth::TimeWrap::Loop);
    const auto hunch = Sampled(ThePool().Named("Hunch"), 0.5F);
    const auto rise = Sampled(ThePool().Named("Rise"), 0.5F);
    const std::vector<float> full(kBoneCount, 1.0F);
    SUBCASE("baked reference: the hunch's half turn and the rise's half move, no rest value added") {
        Rig rig(ThePool(), profile(R"("baked")"));
        Input input(rig.profile);
        input.Param("run", 0.5F).Clock("life", 0.5);
        const auto& pose = rig.Step(input.At(0.5));
        const std::vector<M::LocalTransform> identity(kBoneCount);
        std::vector<M::LocalTransform> motion(kBoneCount);
        motion[kSpine].translation = Mth::Lerp(Mth::Vec3{}, rise[kSpine].translation, 0.5F);
        motion[kSpine].rotation = Mth::Slerp(hunch[kSpine].rotation, Mth::Quaternion{}, 0.5F);
        std::vector<M::LocalTransform> expected(kBoneCount);
        M::ApplyAdditive(below, motion, identity, full, expected);
        for (std::uint32_t i = 0; i < kBoneCount; ++i) {
            CAPTURE(i);
            CHECK(Near(pose[i].translation, expected[i].translation));
            CHECK(Near(pose[i].rotation, expected[i].rotation));
        }
        // In closed form: the spine moves by half the rise's translation.
        CHECK(Near(pose[kSpine].translation, below[kSpine].translation + rise[kSpine].translation * 0.5F));
        CHECK(SameBits(pose[kHead], below[kHead]));
    }
    SUBCASE("reference of the same clips at 0: two reference samples, mixed like the entry's") {
        Rig rig(ThePool(), profile(R"({"same_clip_at":0})"));
        Input input(rig.profile);
        input.Param("run", 0.5F).Clock("life", 0.5);
        const auto& pose = rig.Step(input.At(0.5));
        REQUIRE(rig.plan.layers[1].Entries()[0].referenceCount == 2);
        std::vector<M::LocalTransform> reference(kBoneCount);
        M::Blend(Sampled(ThePool().Named("Hunch"), 0.0F), Sampled(ThePool().Named("Rise"), 0.0F), 0.5F, reference);
        auto first = hunch;
        auto second = rise;
        first[kSpine].translation = reference[kSpine].translation;
        second[kSpine].rotation = reference[kSpine].rotation;
        std::vector<M::LocalTransform> motion(kBoneCount);
        M::Blend(first, second, 0.5F, motion);
        for (std::uint32_t i = 0; i < kBoneCount; ++i) {
            if (i != kSpine) motion[i] = reference[i];
        }
        std::vector<M::LocalTransform> expected(kBoneCount);
        M::ApplyAdditive(below, motion, reference, full, expected);
        for (std::uint32_t i = 0; i < kBoneCount; ++i) {
            CAPTURE(i);
            CHECK(Near(pose[i].translation, expected[i].translation));
            CHECK(Near(pose[i].rotation, expected[i].rotation));
        }
    }
}

TEST_CASE("Evaluate of one layer fading from an override rule to an additive one: the override entries first, then the additive") {
    const std::string text = ProfileText(R"({"name":"act","values":["over","lean"]})",
                                         R"({"name":"base","required":true},{"name":"act","fade_seconds":0.1})",
                                         R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
                                             R"(},{"id":"act.over","layer":"act","source":)" + Source("ActOld") +
                                             R"(},{"id":"act.lean","layer":"act","when":{"act":"lean"},"blend":"additive","reference":"baked","source":)" +
                                             Source("Lean", kLoop) + "}");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    rig.Step(input.At(0.0));
    input.Set("act", "lean").Clock("life", 0.3);
    rig.Step(input.At(1.0));
    const auto& pose = rig.Step(input.At(1.05));
    REQUIRE(rig.plan.layers[1].Entries().size() == 2);
    const float over = rig.plan.layers[1].Entries()[0].weight;
    const float lean = rig.plan.layers[1].Entries()[1].weight;
    const auto base = Sampled(ThePool().Named("Base"), 0.0F);
    const auto old = Sampled(ThePool().Named("ActOld"), 0.0F);
    std::vector<M::LocalTransform> stack = base;
    for (std::uint32_t i = 0; i < kBoneCount; ++i) stack[i].rotation = Mth::Slerp(base[i].rotation, old[i].rotation, over);
    std::vector<M::LocalTransform> motion(kBoneCount);
    const auto sample = Sampled(ThePool().Named("Lean"), 0.3F, Mth::TimeWrap::Loop);
    motion[kSpine].rotation = sample[kSpine].rotation;
    motion[kHead].rotation = sample[kHead].rotation;
    std::vector<M::LocalTransform> expected(kBoneCount);
    M::ApplyAdditive(stack, motion, std::vector<M::LocalTransform>(kBoneCount), std::vector<float>(kBoneCount, lean), expected);
    for (std::uint32_t i = 0; i < kBoneCount; ++i) {
        CAPTURE(i);
        CHECK(Near(pose[i].rotation, expected[i].rotation));
    }
}

TEST_CASE("Evaluate of two profiles on one pool: each entity equals its own evaluation alone, the clips stay unchanged (scene 5)") {
    const std::string first = ProfileText(R"({"name":"act","values":["none","reload"]})",
                                          R"({"name":"base","required":true},{"name":"action","mask":"UpperBody"})",
                                          R"({"id":"base.walk","layer":"base","source":)" + Source("Walk", kLoop) +
                                              R"(},{"id":"action.reload","layer":"action","when":{"act":"reload"},"source":)" +
                                              Source("Reload", kClamp) + "}");
    const std::string second = ProfileText(R"({"name":"act","values":["none","reload"]})",
                                           R"({"name":"base","required":true},{"name":"action","mask":"SoftUpper","fade_seconds":0.1})",
                                           R"({"id":"base.walk","layer":"base","source":)" + Source("Walk", kLoop) +
                                               R"(},{"id":"action.reload","layer":"action","when":{"act":"reload"},"source":)" +
                                               Source("Reload", kLoop) + "}");
    const Pool shared = MakePool();
    const Pool before = shared;
    Rig a(shared, first);
    Rig b(shared, second);
    const Pool aloneA = MakePool();
    const Pool aloneB = MakePool();
    Rig soloA(aloneA, first);
    Rig soloB(aloneB, second);
    Input inputA(a.profile);
    Input inputB(b.profile);
    for (int s = 0; s < 240; ++s) {
        const double t = s / 120.0;
        inputA.Set("act", s >= 40 && s < 150 ? "reload" : "none").Clock("life", t);
        inputB.Set("act", s >= 90 ? "reload" : "none").Clock("life", 2.0 * t + 0.3);
        const auto poseA = a.Step(inputA.At(t));
        const auto poseB = b.Step(inputB.At(t));
        CAPTURE(s);
        CheckSame(poseA, soloA.Step(inputA.At(t)));
        CheckSame(poseB, soloB.Step(inputB.At(t)));
    }
    // The clips, bit for bit as before.
    REQUIRE(shared.clips.size() == before.clips.size());
    for (std::size_t c = 0; c < shared.clips.size(); ++c) {
        const M::AnimationClip& x = shared.clips[c];
        const M::AnimationClip& y = before.clips[c];
        CHECK(x.name == y.name);
        CHECK(SameBits(x.duration, y.duration));
        REQUIRE(x.tracks.size() == y.tracks.size());
        for (std::size_t k = 0; k < x.tracks.size(); ++k) {
            const M::Track& p = x.tracks[k];
            const M::Track& q = y.tracks[k];
            CHECK(p.node == q.node);
            CHECK(p.translation.times == q.translation.times);
            CHECK(p.rotation.times == q.rotation.times);
            REQUIRE(p.translation.values.size() == q.translation.values.size());
            REQUIRE(p.rotation.values.size() == q.rotation.values.size());
            for (std::size_t v = 0; v < p.translation.values.size(); ++v) CHECK(SameBits(p.translation.values[v], q.translation.values[v]));
            for (std::size_t v = 0; v < p.rotation.values.size(); ++v) CHECK(SameBits(p.rotation.values[v], q.rotation.values[v]));
            CHECK(p.scale.times == q.scale.times);
            REQUIRE(p.scale.values.size() == q.scale.values.size());
            for (std::size_t v = 0; v < p.scale.values.size(); ++v) CHECK(SameBits(p.scale.values[v], q.scale.values[v]));
        }
    }
}

TEST_CASE("Evaluate given a binding, skeleton, pose or scratch of another size is a Programmer Error") {
    const std::string text = ProfileText("", R"({"name":"base","required":true})",
                                         R"({"id":"base.walk","layer":"base","source":)" + Source("Walk", kLoop) + "}");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    A::Resolve(rig.profile, input.At(0.0), rig.fades, rig.plan);
    std::vector<M::LocalTransform> shortPose(kBoneCount - 1);
    GYO_CHECK_ASSERTS(AM::Evaluate(rig.binding, ThePool().clips, rig.plan, rig.skeleton, shortPose, rig.scratch));
    AM::EvaluateScratch empty;
    GYO_CHECK_ASSERTS(AM::Evaluate(rig.binding, ThePool().clips, rig.plan, rig.skeleton, rig.pose, empty));
    const std::vector<M::Node> shortSkeleton(rig.skeleton.begin(), rig.skeleton.end() - 1);
    GYO_CHECK_ASSERTS(AM::Evaluate(rig.binding, ThePool().clips, rig.plan, shortSkeleton, rig.pose, rig.scratch));
}

// Research R3: the samples per pose and the time of one, on a body of five layers like the game's. Run by hand
// (--no-skip); the numbers go in the batch's dev_log.
TEST_CASE("measure: samples per pose and the time of one Evaluate" * doctest::skip()) {
    const std::string text = ProfileText(
        R"({"name":"act","values":["none","reload"]})",
        R"({"name":"base","required":true},{"name":"gait","weight":{"param":"move"}},{"name":"aim","mask":"UpperBody"},)"
        R"({"name":"action","mask":"RightHand","fade_seconds":0.1},{"name":"lean","blend":"additive","mask":"SoftUpper"})",
        R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
            R"(},{"id":"gait.blend","layer":"gait","source":{"blend1d":{"param":"run","points":[{"at":0,"clip":{"library":"lib","clip":"Walk"}},{"at":1,"clip":{"library":"lib","clip":"AdsWalk"}}]},"time":{"mode":"phase","clock":"life"}}},)"
            R"({"id":"aim.hold","layer":"aim","source":)" + Source("Aim") +
            R"(},{"id":"action.reload","layer":"action","when":{"act":"reload"},"source":)" + Source("Reload", kClamp) +
            R"(},{"id":"lean.lean","layer":"lean","reference":{"same_clip_at":0},"source":)" + Source("Lean", kLoop) + "}",
        R"(["move","run"])");
    Rig rig(ThePool(), text);
    Input input(rig.profile);
    input.Param("move", 0.7F).Param("run", 0.4F).Set("act", "reload");
    rig.Step(input.At(0.0));
    input.Set("act", "none");
    rig.Step(input.At(1.0));
    input.Clock("life", 1.05);
    A::Resolve(rig.profile, input.At(1.05), rig.fades, rig.plan);
    std::size_t samples = 0;
    for (const A::PlanLayer& layer : rig.plan.layers) {
        for (const A::PlanEntry& entry : layer.Entries()) samples += entry.sampleCount + entry.referenceCount;
    }
    constexpr int kRuns = 20000;
    const auto start = std::chrono::steady_clock::now();
    for (int r = 0; r < kRuns; ++r) AM::Evaluate(rig.binding, ThePool().clips, rig.plan, rig.skeleton, rig.pose, rig.scratch);
    const auto elapsed = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
    MESSAGE("samples per pose " << samples << ", nodes " << kBoneCount << ", " << elapsed / kRuns << " us per Evaluate");
}
