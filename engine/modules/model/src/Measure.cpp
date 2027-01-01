#include "engine/model/Measure.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "engine/model/Animation.hpp"

namespace GYO::Engine::Model {
namespace {

float FarthestFromOne(const Math::Vec3& scale) {
    const auto [low, high] = std::minmax({scale.x, scale.y, scale.z});
    return 1.0F - low > high - 1.0F ? low : high;
}

} // namespace

std::vector<Math::Matrix4> RestNodes(const ModelData& model) {
    std::vector<LocalTransform> rest(model.nodes.size());
    RestPose(model.nodes, rest);
    std::vector<Math::Matrix4> nodes(model.nodes.size());
    ComputeModelSpace(model.nodes, rest, nodes);
    return nodes;
}

std::vector<bool> BonesOf(const ModelData& model) {
    std::vector<bool> joints(model.nodes.size(), false);
    for (const Skin& skin : model.skins) {
        for (const std::uint32_t joint : skin.joints) joints[joint] = true;
    }
    std::vector<bool> bones = joints;
    for (std::uint32_t joint = 0; joint < joints.size(); ++joint) {
        if (!joints[joint]) continue;
        std::uint32_t above = model.nodes[joint].parent;
        while (above != kNoParent && !joints[above]) above = model.nodes[above].parent;
        if (above == kNoParent) continue;
        for (std::uint32_t between = model.nodes[joint].parent; between != above; between = model.nodes[between].parent) bones[between] = true;
    }
    return bones;
}

std::vector<ScaledNode> FindScaled(const ModelData& model, const float tolerance) {
    std::vector<ScaledNode> found;
    const auto isOff = [tolerance](const float factor) { return std::fabs(factor - 1.0F) > tolerance; };
    for (std::uint32_t node = 0; node < model.nodes.size(); ++node) {
        const float factor = FarthestFromOne(model.nodes[node].rest.scale);
        if (isOff(factor)) found.push_back({node, std::nullopt, factor});
    }
    for (std::uint32_t clip = 0; clip < model.clips.size(); ++clip) {
        for (const Track& track : model.clips[clip].tracks) {
            const auto& keys = track.scale.values;
            const auto first = std::ranges::find_if(keys, isOff, FarthestFromOne);
            if (first != keys.end()) found.push_back({track.node, clip, FarthestFromOne(*first)});
        }
    }
    return found;
}

std::vector<SharedBone> RestDifference(const ModelData& model, const ModelData& other) {
    const std::vector<bool> bones = BonesOf(model);
    const std::vector<Math::Matrix4> nodes = RestNodes(model), otherNodes = RestNodes(other);
    const auto at = [](const Math::Matrix4& m) { return Math::Vec3{m.values[12], m.values[13], m.values[14]}; };
    std::vector<SharedBone> shared;
    for (std::uint32_t node = 0; node < model.nodes.size(); ++node) {
        if (!bones[node]) continue;
        if (const auto same = other.FindNode(model.nodes[node].name)) shared.push_back({node, at(nodes[node]), at(otherNodes[*same])});
    }
    return shared;
}

} // namespace GYO::Engine::Model
