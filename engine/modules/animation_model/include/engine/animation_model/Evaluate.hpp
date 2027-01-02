#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "engine/animation/Resolve.hpp"
#include "engine/animation_model/Binding.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/model/ModelData.hpp"

// A playback plan posed on a skeleton (docs/architecture/target/v2/animation.zh-Hant.md section 7.3): from the rest
// pose, each layer in order, per node and per property, as Bevy blends its animation graph.

namespace GYO::Engine::AnimationModel {

// The poses Evaluate works in, one per node each: one per thread, made once for a skeleton (MakeScratch); Evaluate then
// allocates nothing.
struct EvaluateScratch final {
    std::vector<Model::LocalTransform> sample;     // an entry's pose
    std::vector<Model::LocalTransform> second;     // the second sample of a 1D blend
    std::vector<Model::LocalTransform> reference;  // an additive entry's reference
    std::vector<Model::LocalTransform> blended;    // a layer's override entries, accumulated
    std::vector<std::array<float, 3>> total;       // their weight per node and property (translation, rotation, scale)
    std::vector<float> weights;                    // an additive entry's weight per node
    std::vector<std::uint8_t> keyed;               // an entry's Keyed bits per node
    // Rotations in model space, for the layers with a mask.
    std::vector<Math::Quaternion> sampleInModel;     // of sample
    std::vector<Math::Quaternion> referenceInModel;  // of reference
    std::vector<Math::Quaternion> belowInModel;      // of the pose an additive entry goes onto
    std::vector<Math::Quaternion> poseInModel;       // of the pose as it is being made
};

[[nodiscard]] EvaluateScratch MakeScratch(const SkeletalBinding& binding);

// Starts from the rest pose and applies each layer of the plan in order. A layer's weight is held to 0..1 (a layer of
// weight NaN or not above 0 is skipped).
//
// Override entries first: per node and property, an entry contributes w = entry weight x its mask's weight (1 without
// a mask) where its clip has keys for that property (either clip's, for a 1D blend); the contributions accumulate as
// Bevy's combine does (the first sets the value, each next one mixes toward its value by w / the total so far), and the
// result is mixed onto the pose by min(total, 1) x the layer's weight. A property no entry contributes to is left as
// the layers below made it.
//
// Where a mask begins (SkeletalBinding::edges), the rotations accumulated are the ones in model space, and the pose is
// mixed toward the rotation from the node's parent, as this layer has it, that faces that way: what the mask takes faces as its
// clip has it, whichever way the layers below turn the bones it hangs on (an upper body that aims over legs that walk).
// Inside the mask the joints mix as they are, so a node whose clip has no rotation keys there breaks the chain: what hangs
// on it goes on turning with it.
//
// Additive entries follow in the plan's order: Model::ApplyAdditive with the entry's reference (identity for a baked
// one), each node weighted by entry weight x mask weight x layer weight; a property the clip has no keys for moves
// nothing (its motion is the reference). An entry with a mask and a reference to sample turns each node it has rotation
// keys for in model space instead: by the turn there from the reference to the motion, whatever pose the layers
// below hold. (A baked entry has no pose to tell that turn from: it stays in the nodes' own frames.)
//
// A 1D blend's two samples are mixed by its mix, as Bevy's blend node mixes two clips: where only one of its clips has
// keys for a property, an override entry takes that clip's value, an additive one mixes that clip's motion with none.
//
// Normalized sample times are fractions of the clip's duration. The binding, pool, skeleton and scratch are the ones
// the plan's profile was bound with and made for (the plan has a layer for each of the profile's), and out holds one
// transform per node: otherwise a Programmer Error.
void Evaluate(const SkeletalBinding& binding, std::span<const Model::AnimationClip> pool,
              const Animation::PlaybackPlan& plan, std::span<const Model::Node> skeleton,
              std::span<Model::LocalTransform> out, EvaluateScratch& scratch);

} // namespace GYO::Engine::AnimationModel
