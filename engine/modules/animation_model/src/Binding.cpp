#include "engine/animation_model/Binding.hpp"

#include <cmath>
#include <set>
#include <string_view>
#include <utility>

#include "engine/base/Assert.hpp"
#include "engine/model/Mask.hpp"

namespace GYO::Engine::AnimationModel {
namespace {

Base::Err<BindFailure> Fail(const BindCode code, const char* message, std::string detail) {
    return Base::Err(BindFailure::Make(code, message, std::move(detail)));
}

std::uint8_t KeyedOf(const Model::Track& track) noexcept {
    std::uint8_t bits = 0;
    if (!track.translation.Empty()) bits |= kKeyedTranslation;
    if (!track.rotation.Empty()) bits |= kKeyedRotation;
    if (!track.scale.Empty()) bits |= kKeyedScale;
    return bits;
}

// Marks in edges the nodes whose weight is not their parent's. A root node has no parent to turn away from.
void MarkEdges(const std::span<const Model::Node> skeleton, const std::span<const float> weights,
               std::vector<std::uint8_t>& edges) {
    for (std::size_t i = 0; i < skeleton.size(); ++i) {
        const std::uint32_t parent = skeleton[i].parent;
        if (parent == Model::kNoParent || weights[i] == weights[parent]) continue;
        edges.resize(skeleton.size(), 0);
        edges[i] = 1;
    }
}

} // namespace

Base::Result<MaskWeights, BindFailure> BuildMasks(const BoneMasks& masks, const std::span<const Model::Node> skeleton) {
    MaskWeights out;
    for (const NamedMask& mask : masks.masks) {
        auto weights = Model::BuildMask(skeleton, mask.spec);
        if (!weights) {
            return Fail(BindCode::BadMask, "a mask the skeleton does not take", Base::CauseDetail(weights.error(), mask.name));
        }
        out.masks.push_back({mask.name, std::move(weights).value()});
    }
    return out;
}

Base::Result<SkeletalBinding, BindFailure> Bind(const Animation::CompiledProfile& profile,
                                                const std::span<const Model::Node> skeleton, const MaskWeights& masks,
                                                const ResolveClip& resolve,
                                                const std::span<const Model::AnimationClip> pool) {
    std::set<std::string_view> names;
    for (const MaskWeights::Mask& mask : masks.masks) {
        if (!names.insert(mask.name).second) return Fail(BindCode::DuplicateMask, "two masks of one name", mask.name);
        if (mask.weights.size() != skeleton.size()) {
            return Fail(BindCode::BadMask, "a mask's weights are not one per node", mask.name);
        }
        for (const float weight : mask.weights) {
            if (!(weight >= 0.0F && weight <= 1.0F)) {
                return Fail(BindCode::BadMask, "a mask's weight is not finite or outside 0..1", mask.name);
            }
        }
    }
    SkeletalBinding binding;
    binding.nodeCount = static_cast<std::uint32_t>(skeleton.size());
    for (const std::string& name : profile.masks) {
        const MaskWeights::Mask* found = nullptr;
        for (const MaskWeights::Mask& mask : masks.masks) {
            if (mask.name == name) {
                found = &mask;
                break;
            }
        }
        if (found == nullptr) return Fail(BindCode::UnknownMask, "the profile names a mask the masks do not have", name);
        binding.masks.push_back(found->weights);
    }
    binding.edges.resize(profile.layers.size());
    for (const Animation::CompiledRule& rule : profile.rules) {
        if (rule.blend != Animation::Blend::Override || rule.mask == Animation::kNone) continue;
        MarkEdges(skeleton, binding.masks[rule.mask], binding.edges[rule.layer]);
    }
    for (const Animation::ClipName& name : profile.clips) {
        auto index = resolve(name);
        if (!index) return Base::Err(std::move(index).error());
        GYO_ASSERT(*index < pool.size());
        const Model::AnimationClip& clip = pool[*index];
        if (clip.nodeCount != skeleton.size()) {
            return Fail(BindCode::IncompatibleSkeleton, "a clip made for another node count",
                        name.library + " " + name.clip + ": " + std::to_string(clip.nodeCount) + " nodes, the skeleton " +
                            std::to_string(skeleton.size()));
        }
        std::vector<std::uint8_t> keyed(skeleton.size(), 0);
        for (const Model::Track& track : clip.tracks) {
            GYO_ASSERT(track.node < skeleton.size());
            keyed[track.node] |= KeyedOf(track);
        }
        binding.clips.push_back(*index);
        binding.keyed.push_back(std::move(keyed));
    }
    return binding;
}

Base::Result<void, BindFailure> CheckCoverage(const Model::NameBinding& names,
                                                        const std::span<const Model::Node> target,
                                                        const std::span<const std::string> unanimated) {
    std::vector<bool> bound(target.size(), false);
    for (const Model::JointBinding& joint : names.bindings) {
        GYO_ASSERT(joint.target < target.size());
        bound[joint.target] = true;
    }
    std::string missing;
    for (std::size_t i = 0; i < target.size(); ++i) {
        if (bound[i]) continue;
        bool declared = false;
        for (const std::string& name : unanimated) declared = declared || name == target[i].name;
        if (!declared) missing += (missing.empty() ? "" : " ") + target[i].name;
    }
    if (!missing.empty()) {
        return Fail(BindCode::IncompatibleSkeleton, "nodes the clips do not animate and that are not declared unanimated",
                    std::move(missing));
    }
    return {};
}

} // namespace GYO::Engine::AnimationModel
