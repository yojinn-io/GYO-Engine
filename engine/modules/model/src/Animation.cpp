#include "engine/model/Animation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Model {
namespace {

Math::Vec3 Interpolate(const Math::Vec3 a, const Math::Vec3 b, const float s) noexcept { return Math::Lerp(a, b, s); }
Math::Quaternion Interpolate(const Math::Quaternion a, const Math::Quaternion b, const float s) noexcept {
    return Math::Slerp(a, b, s);
}

// The channel's value at time t (Math::FindKeySpan).
template <class T>
T SampleKeys(const Keys<T>& keys, const float t) noexcept {
    const Math::KeySpan span = Math::FindKeySpan(keys.times, t);
    if (span.low == span.high) return keys.values[span.low];
    return Interpolate(keys.values[span.low], keys.values[span.high], span.s);
}

// One node of Blend: translation and scale linearly, rotation by slerp. By
// value, so out may be either input.
LocalTransform Mix(const LocalTransform from, const LocalTransform to, const float weight) noexcept {
    return LocalTransform{Math::Lerp(from.translation, to.translation, weight),
                          Math::Slerp(from.rotation, to.rotation, weight),
                          Math::Lerp(from.scale, to.scale, weight)};
}

// One node of ApplyAdditive. By value, so out may be any input.
LocalTransform Add(const LocalTransform onto, const LocalTransform moved, const LocalTransform from,
                   const float weight) noexcept {
    const Math::Quaternion change = Math::Multiply(Math::Conjugate(Math::NormalizeOrIdentity(from.rotation)),
                                                   Math::NormalizeOrIdentity(moved.rotation));
    return LocalTransform{onto.translation + (moved.translation - from.translation) * weight,
                          Math::NormalizeOrIdentity(Math::Multiply(Math::NormalizeOrIdentity(onto.rotation),
                                                                   Math::Slerp(Math::Quaternion{}, change, weight))),
                          onto.scale + (moved.scale - from.scale) * weight};
}

// A length at or under this fraction of the lengths it comes from is
// rounding, not a direction (float's epsilon is about 1.2e-7).
constexpr float kRelativeZero = 1.0e-6F;
// The same for a squared length in model units: a length of 1e-6.
constexpr float kZeroLengthSquared = kRelativeZero * kRelativeZero;
// The axis v is crossed with in AnyPerpendicular: X unless v is nearly along X.
constexpr float kNearlyAlongX = 0.9F;

// A unit vector at right angles to v (v not 0).
Math::Vec3 AnyPerpendicular(const Math::Vec3 v) noexcept {
    const Math::Vec3 axis =
        std::fabs(v.x) < kNearlyAlongX * Math::Length(v) ? Math::Vec3{1, 0, 0} : Math::Vec3{0, 1, 0};
    return Math::Normalize(Math::Cross(v, axis));
}

// The shortest rotation taking the direction of from to that of to (neither 0).
Math::Quaternion Arc(const Math::Vec3 from, const Math::Vec3 to) noexcept {
    const Math::Vec3 f = Math::Normalize(from);
    const Math::Vec3 t = Math::Normalize(to);
    const float cosine = Math::Dot(f, t);
    if (cosine < -1.0F + kRelativeZero) {
        // Opposite: half a turn about any axis at right angles.
        const Math::Vec3 axis = AnyPerpendicular(f);
        return Math::Quaternion{axis.x, axis.y, axis.z, 0.0F};
    }
    const Math::Vec3 c = Math::Cross(f, t);
    return Math::Normalize(Math::Quaternion{c.x, c.y, c.z, 1.0F + cosine});
}

// A node's position and rotation in model space: the matrices down from its
// root (as ComputeModelSpace), the rotations without their scale.
struct ModelFrame final {
    Math::Vec3 position;
    Math::Quaternion rotation;
};

ModelFrame FrameOf(const std::span<const Node> nodes, const std::span<const LocalTransform> pose,
                   const std::uint32_t node) noexcept {
    Math::Matrix4 matrix = ToMatrix(pose[node]);
    Math::Quaternion rotation = Math::NormalizeOrIdentity(pose[node].rotation);
    for (std::uint32_t p = nodes[node].parent; p != kNoParent; p = nodes[p].parent) {
        matrix = Math::Multiply(ToMatrix(pose[p]), matrix);
        rotation = Math::NormalizeOrIdentity(Math::Multiply(Math::NormalizeOrIdentity(pose[p].rotation), rotation));
    }
    return ModelFrame{Math::TransformPoint(matrix, {0, 0, 0}), rotation};
}

// The rotation in model space of a node's parent (identity for a root node).
Math::Quaternion ParentRotationOf(const std::span<const Node> nodes, const std::span<const LocalTransform> pose,
                                  const std::uint32_t node) noexcept {
    const std::uint32_t parent = nodes[node].parent;
    return parent == kNoParent ? Math::Quaternion{} : FrameOf(nodes, pose, parent).rotation;
}

bool IsBelow(const std::span<const Node> nodes, const std::uint32_t node, const std::uint32_t ancestor) noexcept {
    for (std::uint32_t p = nodes[node].parent; p != kNoParent; p = nodes[p].parent) {
        if (p == ancestor) return true;
    }
    return false;
}

} // namespace

void RestPose(const std::span<const Node> nodes, const std::span<LocalTransform> out) {
    GYO_ASSERT(out.size() == nodes.size());
    for (std::size_t i = 0; i < nodes.size(); ++i) out[i] = nodes[i].rest;
}

void SampleClip(const std::span<const Node> nodes, const AnimationClip& clip, const float seconds, const Wrap wrap,
                const std::span<LocalTransform> out) {
    GYO_ASSERT(out.size() == nodes.size());
    GYO_ASSERT(clip.nodeCount == nodes.size());
    GYO_ASSERT(std::isfinite(seconds));
    RestPose(nodes, out);
    const float t = Math::WrapTime(seconds, clip.duration, wrap);
    for (const Track& track : clip.tracks) {
        LocalTransform& pose = out[track.node];
        if (!track.translation.Empty()) pose.translation = SampleKeys(track.translation, t);
        if (!track.rotation.Empty()) pose.rotation = SampleKeys(track.rotation, t);
        if (!track.scale.Empty()) pose.scale = SampleKeys(track.scale, t);
    }
}

void Blend(const std::span<const LocalTransform> a, const std::span<const LocalTransform> b, const float weight,
           const std::span<LocalTransform> out) {
    GYO_ASSERT(a.size() == b.size() && out.size() == a.size());
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = Mix(a[i], b[i], weight);
}

void Blend(const std::span<const LocalTransform> a, const std::span<const LocalTransform> b,
           const std::span<const float> weights, const std::span<LocalTransform> out) {
    GYO_ASSERT(a.size() == b.size() && out.size() == a.size() && weights.size() == a.size());
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = Mix(a[i], b[i], weights[i]);
}

void ApplyAdditive(const std::span<const LocalTransform> base, const std::span<const LocalTransform> motion,
                   const std::span<const LocalTransform> reference, const float weight,
                   const std::span<LocalTransform> out) {
    GYO_ASSERT(motion.size() == base.size() && reference.size() == base.size() && out.size() == base.size());
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = Add(base[i], motion[i], reference[i], weight);
}

void ApplyAdditive(const std::span<const LocalTransform> base, const std::span<const LocalTransform> motion,
                   const std::span<const LocalTransform> reference, const std::span<const float> weights,
                   const std::span<LocalTransform> out) {
    GYO_ASSERT(motion.size() == base.size() && reference.size() == base.size() && out.size() == base.size() &&
               weights.size() == base.size());
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = Add(base[i], motion[i], reference[i], weights[i]);
}

std::size_t CrossedEvents(const std::span<const float> times, const float from, const float to, const float duration,
                          const Wrap wrap, const std::span<std::uint32_t> out) {
    return Math::CrossedInstants(times, from, to, duration, wrap, out);
}

void SolveTwoBoneIK(const std::span<const Node> nodes, const TwoBoneChain& chain, const Math::Vec3 target,
                    const Math::Vec3 pole, const float weight, const std::span<LocalTransform> pose) {
    GYO_ASSERT(pose.size() == nodes.size());
    GYO_ASSERT(chain.root < nodes.size() && chain.mid < nodes.size() && chain.tip < nodes.size());
    GYO_ASSERT(IsBelow(nodes, chain.mid, chain.root) && IsBelow(nodes, chain.tip, chain.mid));
    GYO_ASSERT(Math::IsFinite(target) && Math::IsFinite(pole) && std::isfinite(weight));
    if (weight == 0.0F) return;
    const ModelFrame root = FrameOf(nodes, pose, chain.root);
    const ModelFrame mid = FrameOf(nodes, pose, chain.mid);
    const Math::Vec3 tip = FrameOf(nodes, pose, chain.tip).position;
    const Math::Vec3 upper = mid.position - root.position;
    const Math::Vec3 lower = tip - mid.position;
    const Math::Vec3 toTarget = target - root.position;
    if (Math::LengthSquared(upper) <= kZeroLengthSquared || Math::LengthSquared(lower) <= kZeroLengthSquared ||
        Math::LengthSquared(toTarget) <= kZeroLengthSquared)
        return;
    const float a = Math::Length(upper);
    const float b = Math::Length(lower);
    const float distance = Math::Length(toTarget);
    const Math::Vec3 u = toTarget / distance;
    // Where mid and tip go (Godot TwoBoneIK3D::_process_joints,
    // scene/3d/two_bone_ik_3d.cpp:780-831): the tip at the target held
    // between the two lengths' difference and their sum (out of reach the
    // chain is straight toward it, nearer the root it folds), the mid on the
    // circle where the two bones' spheres meet, on the pole's side of the
    // line from root to target; with a pole on the line, on the side the mid
    // is now.
    const float reach = std::clamp(distance, std::fabs(a - b), a + b);
    const auto across = [&u](const Math::Vec3 v) { return v - u * Math::Dot(v, u); };
    // The side of point from the line is rounding when it is within what
    // float can tell: a part of the points' sizes (point - root rounds by
    // those) and of point - root through the rounding of u (which rounds by
    // the sizes of target and root over their distance).
    const float uRounding = (Math::Length(target) + Math::Length(root.position)) / distance;
    const auto sideOf = [&](const Math::Vec3 point) {
        const Math::Vec3 v = point - root.position;
        const Math::Vec3 s = across(v);
        const float rounding =
            kRelativeZero * (Math::Length(point) + Math::Length(root.position) + Math::Length(v) * uRounding);
        return Math::LengthSquared(s) <= rounding * rounding ? Math::Vec3{} : s;
    };
    Math::Vec3 side = sideOf(pole);
    if (Math::LengthSquared(side) == 0.0F) side = sideOf(mid.position);
    // Once more across u after normalizing: a side from a vector nearly along
    // u keeps a rounding part along u, which would take the mid off the
    // bones' spheres and the tip off the target.
    side = Math::LengthSquared(side) == 0.0F ? AnyPerpendicular(u) : Math::Normalize(across(Math::Normalize(side)));
    const float along = (reach * reach + a * a - b * b) / (2.0F * reach);
    const float height = std::sqrt(std::max(a * a - along * along, 0.0F));
    const Math::Vec3 midTo = root.position + u * along + side * height;
    const Math::Vec3 tipTo = root.position + u * reach;
    // The root's turn in model space, then the mid's after it (Godot's swing,
    // two_bone_ik_3d.h:163,176). A turn s in model space of a node whose
    // parent turns by q is the local turn inverse(q) * s * q.
    const Math::Quaternion rootTurn = Arc(upper, midTo - root.position);
    const Math::Quaternion midTurn = Arc(Math::Rotate(rootTurn, lower), tipTo - midTo);
    const Math::Quaternion rootParent = ParentRotationOf(nodes, pose, chain.root);
    const Math::Quaternion midParent = Math::Multiply(rootTurn, ParentRotationOf(nodes, pose, chain.mid));
    Math::Quaternion rootLocal = Math::NormalizeOrIdentity(
        Math::Multiply(Math::Conjugate(rootParent), Math::Multiply(rootTurn, root.rotation)));
    Math::Quaternion midLocal = Math::NormalizeOrIdentity(Math::Multiply(
        Math::Conjugate(Math::NormalizeOrIdentity(midParent)),
        Math::Multiply(midTurn, Math::Multiply(rootTurn, mid.rotation))));
    if (weight != 1.0F) {
        // Godot's influence: each rotation from its value in pose
        // (scene/3d/skeleton_3d.cpp:1267).
        rootLocal = Math::Slerp(pose[chain.root].rotation, rootLocal, weight);
        midLocal = Math::Slerp(pose[chain.mid].rotation, midLocal, weight);
    }
    pose[chain.root].rotation = rootLocal;
    pose[chain.mid].rotation = midLocal;
}

void ComputeModelSpace(const std::span<const Node> nodes, const std::span<const LocalTransform> local,
                       const std::span<Math::Matrix4> out) {
    GYO_ASSERT(local.size() == nodes.size() && out.size() == nodes.size());
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const Math::Matrix4 own = ToMatrix(local[i]);
        const std::uint32_t parent = nodes[i].parent;
        out[i] = parent == kNoParent ? own : Math::Multiply(out[parent], own);
    }
}

} // namespace GYO::Engine::Model
