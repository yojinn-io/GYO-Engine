#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "engine/animation/CompiledProfile.hpp"
#include "engine/animation_model/BoneMasks.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/model/Retarget.hpp"

// A compiled profile bound to one skeleton and the caller's clip pool (docs/architecture/target/v2/animation.zh-Hant.md
// section 7): the profile's clip names as pool indices, its mask names as per-node weights, and for each clip which
// properties of which nodes it has keys for. Made once at load; Evaluate reads it every pose.

namespace GYO::Engine::AnimationModel {

// Named per-node weights for one skeleton: what Bind takes. BuildMasks makes them from a mask file; an author may
// give weights made any other way (one weight per node, each from 0 to 1).
struct MaskWeights final {
    struct Mask final {
        std::string name;
        std::vector<float> weights;
    };
    std::vector<Mask> masks;
};

// The first rule broken, in the order BuildMasks and Bind check them (the masks, then the profile's masks, then its
// clips in the profile's order).
enum class BindCode : std::uint8_t {
    // A mask BuildMask refuses (the detail names the mask, then Model::MaskCode and BuildMask's detail), or given
    // weights not one per node, not finite or outside 0..1.
    BadMask = 1,
    // Two masks of one name.
    DuplicateMask = 2,
    // The profile names a mask the masks do not have.
    UnknownMask = 3,
    // The pool has no clip of a name the profile uses (the caller's ResolveClip says so).
    UnknownClip = 4,
    // A clip made for another node count than the skeleton's; or (CheckCoverage) a node of the skeleton that the
    // clips' skeleton does not animate and that is not declared as unanimated.
    IncompatibleSkeleton = 5,
};

[[nodiscard]] constexpr const char* ToString(const BindCode code) noexcept {
    switch (code) {
    case BindCode::BadMask: return "BadMask";
    case BindCode::DuplicateMask: return "DuplicateMask";
    case BindCode::UnknownMask: return "UnknownMask";
    case BindCode::UnknownClip: return "UnknownClip";
    case BindCode::IncompatibleSkeleton: return "IncompatibleSkeleton";
    }
    return "Unknown";
}

using BindFailure = Base::Error<BindCode>;

// Every mask of the file against the skeleton (Model::BuildMask), in the file's order.
[[nodiscard]] Base::Result<MaskWeights, BindFailure> BuildMasks(const BoneMasks& masks, std::span<const Model::Node> skeleton);

// The properties a clip's track has keys for, per node.
enum Keyed : std::uint8_t {
    kKeyedTranslation = 1,
    kKeyedRotation = 2,
    kKeyedScale = 4,
};

struct SkeletalBinding final {
    std::uint32_t nodeCount = 0;
    // Per clip of the profile (CompiledProfile::clips): its index in the pool.
    std::vector<std::uint32_t> clips;
    // Per clip of the profile: per node, the Keyed bits of its track (0 for a node without one).
    std::vector<std::vector<std::uint8_t>> keyed;
    // Per mask of the profile (CompiledProfile::masks): one weight per node.
    std::vector<std::vector<float>> masks;
    // Per layer of the profile: per node, 1 where a mask of one of the layer's override rules changes weight from the
    // node's parent, so what it masks begins (or ends) there; empty for a layer without such a node. By layer, not by
    // the rule that plays: a node would jump when a fading rule leaves.
    std::vector<std::vector<std::uint8_t>> edges;
};

// A profile's clip name to its index in the caller's pool, or a failure (UnknownClip, say) Bind returns as it is.
using ResolveClip = std::function<Base::Result<std::uint32_t, BindFailure>(const Animation::ClipName&)>;

// Binds every clip and mask the profile names. The pool's clips are valid (Model::Validate); an index resolve gives is
// in the pool: otherwise a Programmer Error.
[[nodiscard]] Base::Result<SkeletalBinding, BindFailure> Bind(const Animation::CompiledProfile& profile,
                                                              std::span<const Model::Node> skeleton,
                                                              const MaskWeights& masks, const ResolveClip& resolve,
                                                              std::span<const Model::AnimationClip> pool);

// The skeleton check of a name binding (Model::BindByName from the clips' skeleton to the target): every target node
// is the target of a binding, or its name is in unanimated. The detail names the nodes that are neither. It reads the
// bindings, not unmatchedTarget: a binding the caller dropped before retargeting leaves its node unanimated too.
[[nodiscard]] Base::Result<void, BindFailure> CheckCoverage(const Model::NameBinding& names,
                                                                      std::span<const Model::Node> target,
                                                                      std::span<const std::string> unanimated);

} // namespace GYO::Engine::AnimationModel
