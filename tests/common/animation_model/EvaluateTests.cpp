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

// The same but for the rotations of the nodes where a mask begins (edges): those face in model space as facing has
// them, within 1e-5.
void CheckSameFacing(const std::vector<M::LocalTransform>& pose, std::vector<M::LocalTransform> expected, std::initializer_list<Bone> edges,
                     const std::vector<Mth::Quaternion>& facing) {
    const std::vector<Mth::Quaternion> turned = InModel(pose);
    for (const Bone edge : edges) {
        INFO("edge " << Skeleton()[edge].name);
        CHECK(Close(turned[edge], facing[edge]));
        expected[edge].rotation = pose[edge].rotation;
    }
    CheckSame(pose, expected);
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
            const auto top = Sampled(reload, static_cast<float>(t));
            CheckSameFacing(rig.Step(input.At(t)), Over(below, reload, top, kUpper), {kSpine}, InModel(top));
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
        // The weight changes at the spine and again at what hangs on it: all four are edges.
        auto facing = InModel(top);
        facing[kSpine] = Mth::Slerp(InModel(below)[kSpine], facing[kSpine], 0.5F);
        CheckSameFacing(rig.Step(input.At(0.9)), Over(below, reload, top, {kHead, kHandL, kHandR}), kUpper, facing);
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
    const auto aim = Sampled(ThePool().Named("Aim"), 0.0F);
    const auto aimed = Over(walk, ThePool().Named("Aim"), aim, kUpper);
    // The aim's mask begins at the spine, the reload's at the right hand.
    auto facing = InModel(reload);
    facing[kSpine] = InModel(aim)[kSpine];
    CheckSameFacing(without.Step(a.At(t)), Over(aimed, ThePool().Named("Reload"), reload, {kHandR}), {kSpine, kHandR}, facing);
    const auto adsWalk = Sampled(ThePool().Named("AdsWalk"), t, Mth::TimeWrap::Loop);
    CheckSameFacing(with.Step(b.At(t)), Over(adsWalk, ThePool().Named("Reload"), reload, {kHandR}), {kHandR}, InModel(reload));
}

// The fading rules' masks: old A, new B, the new one faded in to alpha (section 2.6 of the declaration).
TEST_CASE("Evaluate while a rule fades into one of another mask: per bone W is 1, 1 - alpha, alpha or 0 (masks overlapping in part, and not at all)") {
    struct Case final {
        const char* oldMask;
        std::vector<Bone> both, onlyOld, onlyNew, neither;
        std::vector<Bone> edges;  // where one of the two masks begins
    };
    const std::array<Case, 2> cases{{
        {"RightSide", {kHandR}, {kLegR}, {kSpine, kHead, kHandL}, {kRoot, kPelvis, kLegL}, {kSpine, kLegR, kHandR}},
        {"Legs", {}, {kLegL, kLegR}, {kSpine, kHead, kHandL, kHandR}, {kRoot, kPelvis}, {kSpine, kLegL, kLegR}},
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
        // An edge is aimed in model space and every other node at its joint's turn. Comparing an edge in model space
        // holds because this layer leaves the parents of these edges alone, or the edge's own weight is 1.
        const auto turnOf = [&c](const std::vector<M::LocalTransform>& p, const Bone i) {
            return std::find(c.edges.begin(), c.edges.end(), i) == c.edges.end() ? p[i].rotation : InModel(p)[i];
        };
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
                CHECK(Near(turnOf(pose, i), Mth::Slerp(turnOf(old, i), turnOf(next, i), alpha)));
            }
            for (const Bone i : c.onlyOld) {
                CAPTURE(i);
                CHECK(Near(turnOf(pose, i), Mth::Slerp(turnOf(base, i), turnOf(old, i), 1.0F - alpha)));
            }
            for (const Bone i : c.onlyNew) {
                CAPTURE(i);
                CHECK(Near(turnOf(pose, i), Mth::Slerp(turnOf(base, i), turnOf(next, i), alpha)));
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
    // Both nodes are edges of the soft mask, aimed in model space. The layer leaves the spine's parent alone, and the
    // head's weight is 1, so both can be worked out there.
    const auto now = InModel(pose), below = InModel(base), from = InModel(old), to = InModel(next);
    const Mth::Quaternion mixed = Mth::Slerp(from[kSpine], to[kSpine], alpha / total);
    CHECK(Near(now[kSpine], Mth::Slerp(below[kSpine], mixed, total)));
    CHECK(Near(now[kHead], Mth::Slerp(from[kHead], to[kHead], alpha)));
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

// The input of a sweep: the action rule (none, old, new), the stance and the equipment.
struct Config final {
    std::string act = "none";
    std::string stance = "stand";
    std::string equipment = "unarmed";
};

// The base layer's rules (stance, equipment) and the action layer's two (the old one's mask given, the new one's the
// upper body), every layer fading in over fade seconds.
std::string SweepProfile(const std::string& oldMask, const double fade) {
    const std::string seconds = std::to_string(fade);
    return ProfileText(
        R"({"name":"act","values":["none","old","new"]},{"name":"stance","values":["stand","crouch"]},{"name":"equipment","values":["unarmed","pistol"]})",
        R"({"name":"base","required":true,"fade_seconds":)" + seconds + R"(},{"name":"action","fade_seconds":)" + seconds + "}",
        R"({"id":"base.walk","layer":"base","source":)" + Source("Walk", kLoop) +
            R"(},{"id":"base.crouch","layer":"base","when":{"stance":"crouch"},"source":)" + Source("Crouch") +
            R"(},{"id":"base.pistol","layer":"base","when":{"equipment":"pistol"},"priority":5,"source":)" + Source("Pistol") +
            R"(},{"id":"action.old","layer":"action","when":{"act":"old"},"mask":")" + oldMask + R"(","source":)" + Source("ActOld") +
            R"(},{"id":"action.new","layer":"action","when":{"act":"new"},"mask":"UpperBody","source":)" + Source("ActNew") + "}");
}

// Per node of the local pose, a change in each channel the fade blends: the translation's distance, the rotation's
// angle and the scale's distance.
constexpr std::size_t kChannels = 3;
using PerNode = std::array<std::array<double, kChannels>, kBoneCount>;

std::array<double, kChannels> Change(const M::LocalTransform& a, const M::LocalTransform& b) {
    const auto distance = [](const Mth::Vec3 p, const Mth::Vec3 q) {
        const double dx = static_cast<double>(p.x) - q.x, dy = static_cast<double>(p.y) - q.y, dz = static_cast<double>(p.z) - q.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    };
    return {distance(a.translation, b.translation), AngleBetween(a.rotation, b.rotation), distance(a.scale, b.scale)};
}

void Widen(PerNode& into, const std::vector<M::LocalTransform>& a, const std::vector<M::LocalTransform>& b) {
    for (std::uint32_t i = 0; i < kBoneCount; ++i) {
        const std::array<double, kChannels> change = Change(a[i], b[i]);
        for (std::size_t k = 0; k < kChannels; ++k) into[i][k] = std::max(into[i][k], change[k]);
    }
}

constexpr double kStep = 1.0 / 240.0;
constexpr double kFade = 0.15;

// A sweep at 240 steps a second across one switch at 1 s, from 0.9 s to 1.4 s: the largest change of a step, the
// largest step of each side played on its own throughout (the clips' own speed), and the largest distance between the
// two sides, per node and channel. The rotations of edges are taken in model space, where a layer whose mask begins
// there aims them: a fair measure while the layer leaves the parents of those edges alone, or their weight is 1.
struct Swept final {
    PerNode step{}, own{}, apart{};
};
Swept SweepAcross(const std::string& text, const Config& before, const Config& after, const std::vector<Bone>& edges) {
    Rig swept(ThePool(), text), alone(ThePool(), text), other(ThePool(), text);
    Input in(swept.profile), inAlone(alone.profile), inOther(other.profile);
    const auto pose = [&edges](Rig& rig, Input& input, const Config& c, const double t) {
        input.Set("act", c.act).Set("stance", c.stance).Set("equipment", c.equipment).Clock("life", t);
        std::vector<M::LocalTransform> now = rig.Step(input.At(t));
        const std::vector<Mth::Quaternion> turned = InModel(now);
        for (const Bone edge : edges) now[edge].rotation = turned[edge];
        return now;
    };
    Swept sweep;
    std::vector<M::LocalTransform> last, lastAlone, lastOther;
    for (int s = 0; s <= 120; ++s) {
        const double t = 0.9 + s * kStep;
        std::vector<M::LocalTransform> now = pose(swept, in, t < 1.0 ? before : after, t);
        std::vector<M::LocalTransform> a = pose(alone, inAlone, before, t);
        std::vector<M::LocalTransform> b = pose(other, inOther, after, t);
        if (s > 0) {
            Widen(sweep.step, now, last);
            Widen(sweep.own, a, lastAlone);
            Widen(sweep.own, b, lastOther);
        }
        Widen(sweep.apart, a, b);
        last = std::move(now);
        lastAlone = std::move(a);
        lastOther = std::move(b);
    }
    return sweep;
}

// The largest step over its bound, across nodes and channels: at most 1 where the sweep keeps the bound. The bound: the
// clips' own speed plus the weight a step moves (step / fade, linearly) times the distance between the two sides (a
// lerp's step is its share of the distance, a slerp's its share of the angle), with a relative 1e-4 and an absolute
// 1e-6 for the rounding of the float blends (where a side stands still the step meets the bound). It is taken on the
// local pose, the channels the fade blends: in model space the distance between the two sides bounds no node's path
// (the chain's slerps carry a node off the chord), and a bounded local step is a bounded model-space one.
double WorstRatio(const Swept& sweep, const Swept& bounds) {
    const double share = kStep / kFade;
    double worst = 0;
    for (std::uint32_t i = 0; i < kBoneCount; ++i) {
        for (std::size_t k = 0; k < kChannels; ++k) {
            const double bound = (bounds.own[i][k] + share * bounds.apart[i][k]) * (1.0 + 1e-4) + 1e-6;
            worst = std::max(worst, sweep.step[i][k] / bound);
        }
    }
    return worst;
}

} // namespace

TEST_CASE("Evaluate swept at 1/240 s across a switch moves no node of the local pose more in a step than its clips and the fade allow; without fades it jumps (scene 4)") {
    struct Switch {
        std::string name;
        Config before, after;
        bool action = false;  // of the masked layer
    };
    const Config walking;
    const auto with = [](Config c, const std::string& act) {
        c.act = act;
        return c;
    };
    Config crouched, pistol;
    crouched.stance = "crouch";
    pistol.equipment = "pistol";
    // The old action's mask the right side (partly overlapping the new one's upper body) or the legs (not overlapping):
    // the action appearing, changing to the other mask, and leaving; and the base's switches.
    for (const std::string oldMask : {"RightSide", "Legs"}) {
        CAPTURE(oldMask);
        const std::string faded = SweepProfile(oldMask, kFade);
        const std::string instant = SweepProfile(oldMask, 0.0);
        for (const Switch& change : {Switch{"stance", walking, crouched}, Switch{"equipment", walking, pistol},
                                     Switch{"action appears", walking, with(walking, "old"), true},
                                     Switch{"action changes mask", with(walking, "old"), with(walking, "new"), true},
                                     Switch{"action leaves", with(walking, "old"), walking, true}}) {
            CAPTURE(change.name);
            // The base's switches mix every node from its parent.
            std::vector<Bone> edges;
            if (change.action) edges = oldMask == "Legs" ? std::vector<Bone>{kSpine, kLegL, kLegR} : std::vector<Bone>{kSpine, kLegR, kHandR};
            const Swept fading = SweepAcross(faded, change.before, change.after, edges);
            const double ratio = WorstRatio(fading, fading);
            // Negative control: the same switch at once, against the same bound.
            const double jump = WorstRatio(SweepAcross(instant, change.before, change.after, edges), fading);
            MESSAGE(oldMask << " " << change.name << ": worst step over bound, faded " << ratio << ", at once " << jump);
            CHECK(ratio <= 1.0);
            CHECK(jump > 1.0);
        }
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
    CheckSameFacing(pose, Over(below, ThePool().Named("SpineTurn"), turn, {kSpine}), {kSpine}, InModel(turn));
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
        const auto reference = Sampled(ThePool().Named("Lean"), 0.0F);
        // The two nodes the lean turns: by its turn in model space.
        const auto facing = [&] {
            const auto from = InModel(reference), to = InModel(motion);
            auto turned = InModel(below);
            for (const Bone i : {kSpine, kHead}) {
                turned[i] = Mth::Multiply(Mth::Slerp(Mth::Quaternion{}, Mth::Multiply(to[i], Mth::Conjugate(from[i])), weights[i]), turned[i]);
            }
            return turned;
        };
        const auto& pose = rig.Step(input.At(0.6));
        CheckSameFacing(pose, expect(reference, weights), {kSpine, kHead}, facing());
        CHECK(SameBits(pose[kSpine].translation, below[kSpine].translation));
        // A layer weight above 1 is held to 1.
        input.Param("amount", 1.7F);
        for (float& weight : weights) weight *= 2.0F;
        CheckSameFacing(rig.Step(input.At(0.6)), expect(reference, weights), {kSpine, kHead}, facing());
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
    CHECK(Close(InModel(pose)[kSpine], InModel(hunch)[kSpine]));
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

namespace {

constexpr double kDegree = 3.14159265358979323846 / 180.0;

// The pool with a clip "Hips" that turns the pelvis alone.
Pool WithHips(const Mth::Vec3 axis, const float degrees) {
    Pool pool = MakePool();
    pool.clips.push_back(Clip("Hips", 1.0F, {Turning(kPelvis, axis, degrees, degrees, 1.0F)}));
    return pool;
}

} // namespace

TEST_CASE("Evaluate with a masked override over hips turned any way: every node of the mask faces in model space as its own clip has it") {
    // ActNew has keys for every node; Aim has none below the mask, where its own pose is the rest's.
    for (const std::string top : {"ActNew", "Aim"}) {
        const std::string text = ProfileText("", R"({"name":"base","required":true},{"name":"aim","mask":"UpperBody"})",
                                             R"({"id":"base.hips","layer":"base","source":)" + Source("Hips") +
                                                 R"(},{"id":"aim.top","layer":"aim","source":)" + Source(top) + "}");
        const auto own = InModel(Sampled(ThePool().Named(top), 0.0F));
        for (const Mth::Vec3 axis : {kX, kY, kZ}) {
            for (float degrees = -90.0F; degrees <= 90.0F; degrees += 30.0F) {
                CAPTURE(top);
                CAPTURE(degrees);
                const Pool pool = WithHips(axis, degrees);
                Rig rig(pool, text);
                const auto& pose = rig.Step(Input(rig.profile).At(0.0));
                const auto turned = InModel(pose);
                for (const Bone i : kUpper) {
                    CAPTURE(i);
                    CHECK(AngleBetween(turned[i], own[i]) <= 0.01 * kDegree);
                }
                // What is outside the mask is the hips' clip's.
                const auto hips = Sampled(pool.Named("Hips"), 0.0F);
                for (const Bone i : {kRoot, kPelvis, kLegL, kLegR}) CHECK(SameBits(pose[i], hips[i]));
            }
        }
    }
}

TEST_CASE("Evaluate with a masked additive entry: one motion turns each node the same way in model space over any hips and any arms") {
    // The reload's turn from its start, over two poses of every node and over hips alone.
    const auto& reload = ThePool().Named("Reload");
    const auto from = InModel(Sampled(reload, 0.0F)), to = InModel(Sampled(reload, 1.5F));
    for (const float weight : {1.0F, 0.5F}) {
        for (const std::string below : {"Base", "Pistol", "Hips"}) {
            for (const Mth::Vec3 axis : {kX, kY}) {
                CAPTURE(weight);
                CAPTURE(below);
                const Pool pool = WithHips(axis, 70.0F);
                Rig rig(pool, ProfileText("", R"({"name":"base","required":true},{"name":"act","blend":"additive","mask":"UpperBody","weight":{"param":"amount"}})",
                                          R"({"id":"base.below","layer":"base","source":)" + Source(below) +
                                              R"(},{"id":"act.reload","layer":"act","reference":{"same_clip_at":0},"source":)" +
                                              Source("Reload", kClamp) + "}",
                                          R"(["amount"])"));
                Input input(rig.profile);
                input.Param("amount", weight).Clock("life", 1.5);
                const auto& pose = rig.Step(input.At(0.0));
                const auto before = InModel(Sampled(pool.Named(below), 0.0F)), after = InModel(pose);
                for (const Bone i : kUpper) {
                    CAPTURE(i);
                    const Mth::Quaternion turn = Mth::Slerp(Mth::Quaternion{}, Mth::Multiply(to[i], Mth::Conjugate(from[i])), weight);
                    CHECK(AngleBetween(after[i], Mth::Multiply(turn, before[i])) <= 0.01 * kDegree);
                }
            }
        }
    }
}

TEST_CASE("Evaluate with a masked additive entry leaves a node without keys on its parent, and a baked motion in the nodes' own frames") {
    const auto posed = [](const std::string& mask, const std::string& reference) {
        Rig rig(ThePool(), ProfileText("", R"({"name":"base","required":true},{"name":"lean","blend":"additive","mask":")" + mask + R"("})",
                                       R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
                                           R"(},{"id":"lean.lean","layer":"lean","reference":)" + reference + R"(,"source":)" +
                                           Source("Lean", kClamp) + "}"));
        Input input(rig.profile);
        input.Clock("life", 1.0);
        return rig.Step(input.At(0.0));
    };
    const auto base = Sampled(ThePool().Named("Base"), 0.0F);
    // The lean turns the spine, which the mask leaves out, and has no keys for the hand, which it takes.
    const auto hand = posed("RightHand", R"({"same_clip_at":0})");
    for (std::uint32_t i = 0; i < kBoneCount; ++i) {
        CAPTURE(i);
        CHECK(Close(hand[i].rotation, base[i].rotation));
    }
    const auto baked = posed("UpperBody", R"("baked")");
    std::vector<M::LocalTransform> motion(kBoneCount), expected(kBoneCount);
    const auto lean = Sampled(ThePool().Named("Lean"), 1.0F);
    motion[kSpine].rotation = lean[kSpine].rotation;
    motion[kHead].rotation = lean[kHead].rotation;
    M::ApplyAdditive(base, motion, std::vector<M::LocalTransform>(kBoneCount), Masks().masks[0].weights, expected);
    CheckSame(baked, expected);
}

TEST_CASE("Evaluate as a fading rule leaves a layer of two masks: no node jumps when its mask's edge is no longer played") {
    // At half the layer's weight, a hand mixed toward where it faces and one mixed from its parent are not the same.
    struct Case {
        std::string oldMask, newMask;
    };
    for (const Case& c : {Case{"RightSide", "UpperBody"},       // the hand is the old rule's edge, inside the new one's mask
                          Case{"RightHand", "NoRightHand"}}) {  // the hand is the old rule's alone, on a spine the new one turns
        CAPTURE(c.oldMask);
        Rig rig(ThePool(), ProfileText(R"({"name":"act","values":["old","new"]})",
                                       R"({"name":"base","required":true},{"name":"action","weight":{"param":"amount"},"fade_seconds":0.1})",
                                       R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
                                           R"(},{"id":"action.old","layer":"action","when":{"act":"old"},"mask":")" + c.oldMask +
                                           R"(","source":)" + Source("ActOld") +
                                           R"(},{"id":"action.new","layer":"action","when":{"act":"new"},"mask":")" + c.newMask +
                                           R"(","source":)" + Source("ActNew") + "}",
                                       R"(["amount"])"));
        Input input(rig.profile);
        input.Param("amount", 0.5F);
        rig.Step(input.At(0.0));
        input.Set("act", "new");
        rig.Step(input.At(1.0));
        const auto fading = rig.Step(input.At(1.09999));
        REQUIRE(rig.plan.layers[1].Entries().size() == 2);
        const auto left = rig.Step(input.At(1.10001));
        REQUIRE(rig.plan.layers[1].Entries().size() == 1);
        for (std::uint32_t i = 0; i < kBoneCount; ++i) {
            CAPTURE(i);
            // The fade moves 1e-4 of its way, of at most half a turn.
            CHECK(AngleBetween(fading[i].rotation, left[i].rotation) <= 0.05 * kDegree);
        }
    }
}

TEST_CASE("Evaluate with a masked override whose clip has no rotation keys where the mask begins: what hangs there turns with the hips") {
    Pool pool = WithHips(kY, 40.0F);
    pool.clips.push_back(Clip("HandOnly", 1.0F, {Turning(kHandR, kX, 30.0F, 30.0F, 1.0F)}));
    Rig rig(pool, ProfileText("", R"({"name":"base","required":true},{"name":"aim","mask":"UpperBody"})",
                              R"({"id":"base.hips","layer":"base","source":)" + Source("Hips") +
                                  R"(},{"id":"aim.hand","layer":"aim","source":)" + Source("HandOnly") + "}"));
    const auto& pose = rig.Step(Input(rig.profile).At(0.0));
    const M::AnimationClip& hand = pool.Named("HandOnly");
    CheckSame(pose, Over(Sampled(pool.Named("Hips"), 0.0F), hand, Sampled(hand, 0.0F), kUpper));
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
