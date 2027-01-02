#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <ostream>  // doctest streams strings and string views into std::ostream (MSVC: C2027 without it)
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "doctest/doctest.h"
#include "engine/animation/CompiledProfile.hpp"
#include "engine/animation/ProfileDocument.hpp"
#include "engine/animation/Resolve.hpp"
#include "engine/animation_model/Binding.hpp"
#include "engine/animation_model/Evaluate.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/ModelData.hpp"

// A skeleton of eight nodes, clips and profiles written for the tests, and the means to bind and pose them.

namespace GYO::Test::AnimationModel {

namespace A = Engine::Animation;
namespace AM = Engine::AnimationModel;
namespace M = Engine::Model;
namespace Mth = Engine::Math;

enum Bone : std::uint32_t { kRoot, kPelvis, kLegL, kLegR, kSpine, kHead, kHandL, kHandR, kBoneCount };

inline Mth::Quaternion Turn(Mth::Vec3 axis, float degrees);

// The spine and the head rest turned, so a rest value taken for motion shows.
inline std::vector<M::Node> Skeleton() {
    const auto node = [](std::string name, const std::uint32_t parent, const Mth::Vec3 at) {
        M::Node n;
        n.name = std::move(name);
        n.parent = parent;
        n.rest.translation = at;
        return n;
    };
    std::vector<M::Node> nodes{node("root", M::kNoParent, {0.0F, 0.0F, 0.0F}),  node("pelvis", kRoot, {0.0F, 1.0F, 0.0F}),
            node("leg_l", kPelvis, {0.1F, -0.1F, 0.0F}),     node("leg_r", kPelvis, {-0.1F, -0.1F, 0.0F}),
            node("spine", kPelvis, {0.0F, 0.2F, 0.0F}),      node("head", kSpine, {0.0F, 0.4F, 0.0F}),
            node("hand_l", kSpine, {0.3F, 0.3F, 0.0F}),      node("hand_r", kSpine, {-0.3F, 0.3F, 0.0F})};
    nodes[kSpine].rest.rotation = Turn({0.0F, 1.0F, 0.0F}, 30.0F);
    nodes[kHead].rest.rotation = Turn({1.0F, 0.0F, 0.0F}, 10.0F);
    return nodes;
}

inline Mth::Quaternion Turn(const Mth::Vec3 axis, const float degrees) {
    return Mth::MakeQuaternionFromAxisAngle(axis, degrees * 3.14159265F / 180.0F);
}

// A track that turns its node about axis from one angle to another over the duration (one key when they are equal).
inline M::Track Turning(const std::uint32_t node, const Mth::Vec3 axis, const float from, const float to, const float duration) {
    M::Track track;
    track.node = node;
    track.rotation.times = {0.0F};
    track.rotation.values = {Turn(axis, from)};
    if (from != to) {
        track.rotation.times.push_back(duration);
        track.rotation.values.push_back(Turn(axis, to));
    }
    return track;
}

inline M::Track Moving(const std::uint32_t node, const Mth::Vec3 from, const Mth::Vec3 to, const float duration) {
    M::Track track;
    track.node = node;
    track.translation.times = {0.0F, duration};
    track.translation.values = {from, to};
    return track;
}

inline M::AnimationClip Clip(std::string name, const float duration, std::vector<M::Track> tracks) {
    M::AnimationClip clip;
    clip.name = std::move(name);
    clip.duration = duration;
    clip.nodeCount = kBoneCount;
    clip.tracks = std::move(tracks);
    return clip;
}

// A still pose: every node turned about its own axis by base + step x node (one rotation key each).
inline M::AnimationClip Pose(std::string name, const float base, const float step) {
    std::vector<M::Track> tracks;
    for (std::uint32_t i = 0; i < kBoneCount; ++i) {
        const Mth::Vec3 axis = i % 3 == 0 ? Mth::Vec3{1.0F, 0.0F, 0.0F} : i % 3 == 1 ? Mth::Vec3{0.0F, 1.0F, 0.0F} : Mth::Vec3{0.0F, 0.0F, 1.0F};
        const float angle = base + step * static_cast<float>(i);
        tracks.push_back(Turning(i, axis, angle, angle, 1.0F));
    }
    return Clip(std::move(name), 1.0F, std::move(tracks));
}

// The clip pool of the tests, by name.
struct Pool final {
    std::vector<M::AnimationClip> clips;

    [[nodiscard]] AM::ResolveClip Resolver() const {
        return [this](const A::ClipName& name) -> Engine::Base::Result<std::uint32_t, AM::BindFailure> {
            for (std::uint32_t i = 0; i < clips.size(); ++i) {
                if (clips[i].name == name.clip) return i;
            }
            return Engine::Base::Err(AM::BindFailure::Make(AM::BindCode::UnknownClip, "no clip of that name", name.clip));
        };
    }
    [[nodiscard]] const M::AnimationClip& Named(const std::string_view name) const {
        for (const M::AnimationClip& clip : clips) {
            if (clip.name == name) return clip;
        }
        FAIL("no clip " << name);
        return clips.front();
    }
};

// Weights per node by bone, 0 for the others.
inline AM::MaskWeights::Mask MaskOf(std::string name, std::initializer_list<std::pair<Bone, float>> bones) {
    AM::MaskWeights::Mask mask{std::move(name), std::vector<float>(kBoneCount, 0.0F)};
    for (const auto& [bone, weight] : bones) mask.weights[bone] = weight;
    return mask;
}

// The masks of the tests: UpperBody (spine and below it), RightSide (right leg and hand), Legs, RightHand,
// SoftUpper (UpperBody with the spine at 0.5), and NoRightHand (UpperBody but for the right hand).
inline AM::MaskWeights Masks() {
    return {{MaskOf("UpperBody", {{kSpine, 1.0F}, {kHead, 1.0F}, {kHandL, 1.0F}, {kHandR, 1.0F}}),
             MaskOf("RightSide", {{kLegR, 1.0F}, {kHandR, 1.0F}}), MaskOf("Legs", {{kLegL, 1.0F}, {kLegR, 1.0F}}),
             MaskOf("RightHand", {{kHandR, 1.0F}}),
             MaskOf("SoftUpper", {{kSpine, 0.5F}, {kHead, 1.0F}, {kHandL, 1.0F}, {kHandR, 1.0F}}),
             MaskOf("NoRightHand", {{kSpine, 1.0F}, {kHead, 1.0F}, {kHandL, 1.0F}})}};
}

inline A::CompiledProfile Compiled(const std::string& text) {
    auto document = A::ParseProfile(text);
    INFO(text);
    REQUIRE_MESSAGE(document.has_value(), (document.has_value() ? std::string() : document.error().message + " " + document.error().detail));
    auto compiled = A::Compile(*document, {});
    REQUIRE_MESSAGE(compiled.has_value(), (compiled.has_value() ? std::string() : std::string(A::ToString(compiled.error().code)) + " " + compiled.error().detail));
    return *std::move(compiled);
}

// A clip reference of the pool and a time, as a profile writes them.
inline std::string Source(const std::string_view clip, const std::string_view time = R"({"mode":"still","at":0})") {
    return R"({"clip":{"library":"lib","clip":")" + std::string(clip) + R"("},"time":)" + std::string(time) + "}";
}

inline std::string ProfileText(const std::string& dimensions, const std::string& layers, const std::string& rules,
                               const std::string& params = "[]") {
    return R"({"schema":"gyo.animation_profile","version":1,"dimensions":[)" + dimensions + R"(],"params":)" + params +
           R"(,"clocks":["life"],"layers":[)" + layers + R"(],"rules":[)" + rules + "]}";
}

// A profile bound to the skeleton and pool, with its fades, plan and scratch: one entity's animation.
struct Rig final {
    std::vector<M::Node> skeleton = Skeleton();
    const Pool* pool;
    A::CompiledProfile profile;
    AM::SkeletalBinding binding;
    A::LayerFades fades;
    A::PlaybackPlan plan;
    AM::EvaluateScratch scratch;
    std::vector<M::LocalTransform> pose = std::vector<M::LocalTransform>(kBoneCount);

    Rig(const Pool& clips, const std::string& text, const AM::MaskWeights& masks = Masks(), const std::size_t capacity = 4)
        : pool(&clips), profile(Compiled(text)) {
        auto bound = AM::Bind(profile, skeleton, masks, clips.Resolver(), clips.clips);
        REQUIRE_MESSAGE(bound.has_value(), (bound.has_value() ? std::string() : std::string(AM::ToString(bound.error().code)) + " " + bound.error().detail));
        binding = *std::move(bound);
        fades = A::MakeFades(profile, capacity);
        plan = A::MakePlan(profile, capacity);
        scratch = AM::MakeScratch(binding);
    }

    // Resolves the input and poses the skeleton.
    const std::vector<M::LocalTransform>& Step(const A::ResolveInput& input) {
        A::Resolve(profile, input, fades, plan);
        AM::Evaluate(binding, pool->clips, plan, skeleton, pose, scratch);
        return pose;
    }
};

// The game's input by name: every dimension at its first value, every param and clock 0, until set.
class Input final {
public:
    explicit Input(const A::CompiledProfile& profile)
        : profile_(&profile), values_(profile.dimensions.size(), A::ValueId{}), params_(profile.params.size(), 0.0F),
          clocks_(profile.clocks.size(), 0.0), variants_(profile.variants.size(), 0) {}

    Input& Set(const std::string_view dimension, const std::string_view value) {
        const auto d = A::FindDimension(*profile_, dimension);
        REQUIRE(d.has_value());
        const auto v = A::FindValue(*profile_, *d, value);
        REQUIRE(v.has_value());
        values_[static_cast<std::size_t>(*d)] = *v;
        return *this;
    }
    Input& Param(const std::string_view name, const float value) {
        const auto p = A::FindParam(*profile_, name);
        REQUIRE(p.has_value());
        params_[static_cast<std::size_t>(*p)] = value;
        return *this;
    }
    Input& Clock(const std::string_view name, const double value) {
        const auto c = A::FindClock(*profile_, name);
        REQUIRE(c.has_value());
        clocks_[static_cast<std::size_t>(*c)] = value;
        return *this;
    }
    [[nodiscard]] A::ResolveInput At(const double now) const { return {now, values_, params_, clocks_, variants_}; }

private:
    const A::CompiledProfile* profile_;
    std::vector<A::ValueId> values_;
    std::vector<float> params_;
    std::vector<double> clocks_;
    std::vector<std::uint32_t> variants_;
};

// The clip sampled alone at a time in seconds.
inline std::vector<M::LocalTransform> Sampled(const M::AnimationClip& clip, const float seconds, const Mth::TimeWrap wrap = Mth::TimeWrap::Clamp) {
    std::vector<M::LocalTransform> out(kBoneCount);
    const std::vector<M::Node> skeleton = Skeleton();
    M::SampleClip(skeleton, clip, seconds, wrap, out);
    return out;
}

inline bool SameBits(const float a, const float b) { return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b); }
inline bool SameBits(const Mth::Vec3 a, const Mth::Vec3 b) { return SameBits(a.x, b.x) && SameBits(a.y, b.y) && SameBits(a.z, b.z); }
inline bool SameBits(const Mth::Quaternion a, const Mth::Quaternion b) {
    return SameBits(a.x, b.x) && SameBits(a.y, b.y) && SameBits(a.z, b.z) && SameBits(a.w, b.w);
}
inline bool SameBits(const M::LocalTransform& a, const M::LocalTransform& b) {
    return SameBits(a.translation, b.translation) && SameBits(a.rotation, b.rotation) && SameBits(a.scale, b.scale);
}

// Equal rotations within tolerance (q and -q are one rotation).
inline bool Near(const Mth::Quaternion a, const Mth::Quaternion b, const float tolerance = 1e-5F) {
    return 1.0F - std::abs(Mth::Dot(a, b)) <= tolerance;
}
// Each component within tolerance, whichever sign the rotations have: a thousandth of a degree, where Near is half a one.
inline bool Close(const Mth::Quaternion a, const Mth::Quaternion b, const float tolerance = 1e-5F) {
    const float sign = Mth::Dot(a, b) < 0.0F ? -1.0F : 1.0F;
    return std::abs(a.x - sign * b.x) <= tolerance && std::abs(a.y - sign * b.y) <= tolerance && std::abs(a.z - sign * b.z) <= tolerance &&
           std::abs(a.w - sign * b.w) <= tolerance;
}
// The angle from one rotation to another in radians (of conj(a) * b, in double and by atan2: acos of a float dot is
// coarse near 0).
inline double AngleBetween(const Mth::Quaternion a, const Mth::Quaternion b) {
    const double ax = a.x, ay = a.y, az = a.z, aw = a.w;
    const double bx = b.x, by = b.y, bz = b.z, bw = b.w;
    const double w = aw * bw + ax * bx + ay * by + az * bz;
    const double x = aw * bx - ax * bw - ay * bz + az * by;
    const double y = aw * by + ax * bz - ay * bw - az * bx;
    const double z = aw * bz - ax * by + ay * bx - az * bw;
    return 2.0 * std::atan2(std::sqrt(x * x + y * y + z * z), std::abs(w));
}
// Each node's rotation in model space: its own after all its parents'.
inline std::vector<Mth::Quaternion> InModel(const std::vector<M::LocalTransform>& pose) {
    const std::vector<M::Node> skeleton = Skeleton();
    std::vector<Mth::Quaternion> out;
    for (std::size_t i = 0; i < pose.size(); ++i) {
        const std::uint32_t parent = skeleton[i].parent;
        out.push_back(parent == M::kNoParent ? pose[i].rotation : Mth::Multiply(out[parent], pose[i].rotation));
    }
    return out;
}
inline bool Near(const Mth::Vec3 a, const Mth::Vec3 b, const float tolerance = 1e-5F) {
    return std::abs(a.x - b.x) <= tolerance && std::abs(a.y - b.y) <= tolerance && std::abs(a.z - b.z) <= tolerance;
}

} // namespace GYO::Test::AnimationModel
