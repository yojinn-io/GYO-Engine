#include "engine/model/Mask.hpp"

#include <cmath>
#include <cstddef>
#include <optional>
#include <string_view>

namespace GYO::Engine::Model {
namespace {

Base::Err<MaskFailure> Fail(const MaskCode code, const char* message, std::string detail) {
    return Base::Err(MaskFailure::Make(code, message, std::move(detail)));
}

// The only node with the name, or the failure that says why there is none.
Base::Result<std::uint32_t, MaskFailure> FindOnly(std::span<const Node> nodes, const std::string_view name) {
    std::optional<std::uint32_t> found;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (nodes[i].name != name) {
            continue;
        }
        if (found) {
            return Fail(MaskCode::AmbiguousNode, "a mask names a node, and more than one node has that name",
                        std::string(name));
        }
        found = static_cast<std::uint32_t>(i);
    }
    if (!found) {
        return Fail(MaskCode::UnknownNode, "a mask names no node", std::string(name));
    }
    return *found;
}

// Sets the subtree under root to value. Parents precede their children, so a
// node is in the subtree when it is the root or its parent is.
void SetSubtree(std::span<const Node> nodes, const std::uint32_t root, const float value,
                std::vector<float>& weights) {
    std::vector<bool> inside(nodes.size(), false);
    for (std::size_t i = root; i < nodes.size(); ++i) {
        const std::uint32_t parent = nodes[i].parent;
        inside[i] = i == root || (parent != kNoParent && inside[parent]);
        if (inside[i]) {
            weights[i] = value;
        }
    }
}

} // namespace

Base::Result<std::vector<float>, MaskFailure> BuildMask(std::span<const Node> nodes, const MaskSpec& spec) {
    std::vector<float> weights(nodes.size(), 0.0F);
    for (const std::string& name : spec.include) {
        auto root = FindOnly(nodes, name);
        if (!root) {
            return Base::Err(std::move(root).error());
        }
        SetSubtree(nodes, *root, 1.0F, weights);
    }
    for (const std::string& name : spec.exclude) {
        auto root = FindOnly(nodes, name);
        if (!root) {
            return Base::Err(std::move(root).error());
        }
        SetSubtree(nodes, *root, 0.0F, weights);
    }
    for (const auto& [name, weight] : spec.weights) {
        auto node = FindOnly(nodes, name);
        if (!node) {
            return Base::Err(std::move(node).error());
        }
        if (!std::isfinite(weight) || weight < 0.0F || weight > 1.0F) {
            return Fail(MaskCode::BadWeight, "a mask weight is not finite or outside [0, 1]", name);
        }
        weights[*node] = weight;
    }
    return weights;
}

} // namespace GYO::Engine::Model
