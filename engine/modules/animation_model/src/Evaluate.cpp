#include "engine/animation_model/Evaluate.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/model/Animation.hpp"

namespace GYO::Engine::AnimationModel {
namespace {

using Animation::PlanEntry;
using Animation::PlanSample;
using Model::LocalTransform;

// A looping time is wrapped while it is still a double: a long-running clock as a float has lost milliseconds before
// the loop could take its whole cycles off.
void SampleInto(const Model::AnimationClip& clip, const PlanSample& sample, const std::span<const Model::Node> skeleton,
                const std::span<LocalTransform> out) {
    const double duration = clip.duration;
    double seconds = sample.mode == Animation::SampleTime::Normalized ? sample.time * duration : sample.time;
    if (sample.wrap == Math::TimeWrap::Loop && duration > 0.0) {
        seconds = std::fmod(seconds, duration);
        if (seconds < 0.0) seconds += duration;
    }
    Model::SampleClip(skeleton, clip, static_cast<float>(seconds), sample.wrap, out);
}

// Each property of pose the bits do not have, set to its value in from.
void TakeUnkeyed(const std::span<LocalTransform> pose, const std::span<const std::uint8_t> keyed,
          const std::span<const LocalTransform> from) {
    for (std::size_t i = 0; i < pose.size(); ++i) {
        if (!(keyed[i] & kKeyedTranslation)) pose[i].translation = from[i].translation;
        if (!(keyed[i] & kKeyedRotation)) pose[i].rotation = from[i].rotation;
        if (!(keyed[i] & kKeyedScale)) pose[i].scale = from[i].scale;
    }
}

// The entry's pose into scratch.sample and the Keyed bits of each node (either clip's, for a 1D blend) into
// scratch.keyed. A property the clips have no keys for is not the entry's: an override entry keeps the rest value
// there (it contributes nothing), an additive one its reference (it moves nothing), so ReferencePose comes first. A 1D
// blend mixes its two samples by mix, as Bevy's blend node does its two clips: where only one clip has keys, the
// other is its value (an override entry takes that clip's value; an additive one mixes its motion from the reference).
void EntryPose(const SkeletalBinding& binding, const std::span<const Model::AnimationClip> pool, const PlanEntry& entry,
               const std::span<const Model::Node> skeleton, EvaluateScratch& scratch) {
    const bool additive = entry.blend == Animation::Blend::Additive;
    const std::uint32_t first = entry.samples[0].clip;
    SampleInto(pool[binding.clips[first]], entry.samples[0], skeleton, scratch.sample);
    std::copy(binding.keyed[first].begin(), binding.keyed[first].end(), scratch.keyed.begin());
    if (additive) TakeUnkeyed(scratch.sample, binding.keyed[first], scratch.reference);
    if (entry.sampleCount != 2) return;
    const std::uint32_t second = entry.samples[1].clip;
    SampleInto(pool[binding.clips[second]], entry.samples[1], skeleton, scratch.second);
    const std::span<const std::uint8_t> other = binding.keyed[second];
    if (additive) {
        TakeUnkeyed(scratch.second, other, scratch.reference);
    } else {
        TakeUnkeyed(scratch.second, other, scratch.sample);
        TakeUnkeyed(scratch.sample, binding.keyed[first], scratch.second);
    }
    Model::Blend(scratch.sample, scratch.second, entry.mix, scratch.sample);
    for (std::size_t i = 0; i < scratch.keyed.size(); ++i) scratch.keyed[i] |= other[i];
}

// The additive entry's reference into scratch.reference: its samples (mixed like the entry's), or identity (baked).
void ReferencePose(const SkeletalBinding& binding, const std::span<const Model::AnimationClip> pool, const PlanEntry& entry,
                   const std::span<const Model::Node> skeleton, EvaluateScratch& scratch) {
    if (entry.referenceCount == 0) {
        std::fill(scratch.reference.begin(), scratch.reference.end(), LocalTransform{});
        return;
    }
    SampleInto(pool[binding.clips[entry.referenceSamples[0].clip]], entry.referenceSamples[0], skeleton, scratch.reference);
    if (entry.referenceCount == 2) {
        SampleInto(pool[binding.clips[entry.referenceSamples[1].clip]], entry.referenceSamples[1], skeleton, scratch.second);
        Model::Blend(scratch.reference, scratch.second, entry.mix, scratch.reference);
    }
}

float MaskWeight(const SkeletalBinding& binding, const PlanEntry& entry, const std::size_t node) noexcept {
    return entry.mask == Animation::kNone ? 1.0F : binding.masks[entry.mask][node];
}

// One contribution to an accumulator (Bevy's combine): the first sets the value, the next ones mix toward theirs by
// their share of the total so far.
template <class T, class Mix>
void Accumulate(T& value, float& total, const T& contribution, const float w, Mix mix) {
    if (total == 0.0F) {
        value = contribution;
        total = w;
        return;
    }
    total += w;
    value = mix(value, contribution, w / total);
}

// The pose moved toward a layer's value by s: the value itself at s = 1 (the same rotation as interpolating to 1, which
// may give it with the other sign), so a single layer at full weight poses exactly as its sample.
template <class T, class Interpolate>
void MoveToward(T& pose, const T& value, const float s, Interpolate interpolate) {
    pose = s >= 1.0F ? value : interpolate(pose, value, s);
}

Math::Vec3 Lerp(const Math::Vec3 a, const Math::Vec3 b, const float s) { return Math::Lerp(a, b, s); }
Math::Quaternion Slerp(const Math::Quaternion a, const Math::Quaternion b, const float s) { return Math::Slerp(a, b, s); }

} // namespace

EvaluateScratch MakeScratch(const SkeletalBinding& binding) {
    const std::size_t n = binding.nodeCount;
    EvaluateScratch scratch;
    scratch.sample.resize(n);
    scratch.second.resize(n);
    scratch.reference.resize(n);
    scratch.blended.resize(n);
    scratch.total.resize(n);
    scratch.weights.resize(n);
    scratch.keyed.resize(n);
    return scratch;
}

void Evaluate(const SkeletalBinding& binding, const std::span<const Model::AnimationClip> pool,
              const Animation::PlaybackPlan& plan, const std::span<const Model::Node> skeleton,
              const std::span<LocalTransform> out, EvaluateScratch& scratch) {
    const std::size_t n = binding.nodeCount;
    GYO_ASSERT(skeleton.size() == n && out.size() == n);
    GYO_ASSERT(scratch.sample.size() == n && scratch.second.size() == n && scratch.reference.size() == n &&
               scratch.blended.size() == n && scratch.total.size() == n && scratch.weights.size() == n &&
               scratch.keyed.size() == n);
    Model::RestPose(skeleton, out);
    for (const Animation::PlanLayer& layer : plan.layers) {
        const float layerWeight = std::clamp(layer.weight, 0.0F, 1.0F);
        if (!(layerWeight > 0.0F)) continue;
        const std::span<const PlanEntry> entries = layer.Entries();
        // Override entries, accumulated per node and property.
        bool any = false;
        for (const PlanEntry& entry : entries) {
            if (entry.blend != Animation::Blend::Override || !(entry.weight > 0.0F)) continue;
            if (!any) {
                std::fill(scratch.total.begin(), scratch.total.end(), std::array<float, 3>{});
                any = true;
            }
            EntryPose(binding, pool, entry, skeleton, scratch);
            for (std::size_t i = 0; i < n; ++i) {
                const float w = entry.weight * MaskWeight(binding, entry, i);
                if (!(w > 0.0F)) continue;
                const std::uint8_t keyed = scratch.keyed[i];
                LocalTransform& value = scratch.blended[i];
                std::array<float, 3>& total = scratch.total[i];
                if (keyed & kKeyedTranslation) Accumulate(value.translation, total[0], scratch.sample[i].translation, w, Lerp);
                if (keyed & kKeyedRotation) Accumulate(value.rotation, total[1], scratch.sample[i].rotation, w, Slerp);
                if (keyed & kKeyedScale) Accumulate(value.scale, total[2], scratch.sample[i].scale, w, Lerp);
            }
        }
        if (any) {
            for (std::size_t i = 0; i < n; ++i) {
                const std::array<float, 3>& total = scratch.total[i];
                const LocalTransform& value = scratch.blended[i];
                if (total[0] > 0.0F) MoveToward(out[i].translation, value.translation, std::min(total[0], 1.0F) * layerWeight, Lerp);
                if (total[1] > 0.0F) MoveToward(out[i].rotation, value.rotation, std::min(total[1], 1.0F) * layerWeight, Slerp);
                if (total[2] > 0.0F) MoveToward(out[i].scale, value.scale, std::min(total[2], 1.0F) * layerWeight, Lerp);
            }
        }
        // Additive entries, in order.
        for (const PlanEntry& entry : entries) {
            if (entry.blend != Animation::Blend::Additive || !(entry.weight > 0.0F)) continue;
            ReferencePose(binding, pool, entry, skeleton, scratch);
            EntryPose(binding, pool, entry, skeleton, scratch);
            for (std::size_t i = 0; i < n; ++i) scratch.weights[i] = entry.weight * MaskWeight(binding, entry, i) * layerWeight;
            Model::ApplyAdditive(out, scratch.sample, scratch.reference, scratch.weights, out);
        }
    }
}

} // namespace GYO::Engine::AnimationModel
