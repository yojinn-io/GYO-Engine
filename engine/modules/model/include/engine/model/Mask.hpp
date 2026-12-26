#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/model/ModelData.hpp"

// Per-node weights from a description by node name (model.zh-Hant.md section
// 4.8). A pure function: which nodes a mask covers is the author's data; the
// weights it gives are what the per-node Blend and ApplyAdditive take.

namespace GYO::Engine::Model {

// The first rule broken, in the order BuildMask checks the spec (include,
// then exclude, then weights; each list in order).
enum class MaskCode : std::uint8_t {
    // A name is on no node.
    UnknownNode = 1,
    // A name is on more than one node, so which subtree or node it means is
    // not known.
    AmbiguousNode = 2,
    // A weight is not finite or outside [0, 1].
    BadWeight = 3,
};

[[nodiscard]] constexpr const char* ToString(const MaskCode code) noexcept {
    switch (code) {
    case MaskCode::UnknownNode: return "UnknownNode";
    case MaskCode::AmbiguousNode: return "AmbiguousNode";
    case MaskCode::BadWeight: return "BadWeight";
    }
    return "Unknown";
}

using MaskFailure = Base::Error<MaskCode>;

// Names are compared byte for byte with Node::name.
struct MaskSpec final {
    // Subtree roots: the node and every descendant get weight 1.
    std::vector<std::string> include;
    // Subtrees set back to 0 after include.
    std::vector<std::string> exclude;
    // One node's own weight (not its descendants'), set last, in order: a
    // later entry for the same node wins.
    std::vector<std::pair<std::string, float>> weights;
};

// One weight per node, in node order. Every node starts at 0, so an empty
// spec gives all 0. nodes are a valid node list (parents precede children,
// Validate).
[[nodiscard]] Base::Result<std::vector<float>, MaskFailure> BuildMask(std::span<const Node> nodes,
                                                                      const MaskSpec& spec);

} // namespace GYO::Engine::Model
