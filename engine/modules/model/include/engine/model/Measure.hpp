#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/model/ModelData.hpp"

// Measuring a model, for whoever has rules for models: pure functions that say
// what is there. What is allowed, and what is said of it, is the caller's. The
// model is valid (Validate).

namespace GYO::Engine::Model {

// Every node's transform in model space at rest.
[[nodiscard]] std::vector<Math::Matrix4> RestNodes(const ModelData& model);

// The bones of the model, by node: the nodes a skin moves, and those between
// two of them (one with no vertex of its own still carries what hangs from it).
[[nodiscard]] std::vector<bool> BonesOf(const ModelData& model);

// A node that is not as large as it is made.
struct ScaledNode final {
    std::uint32_t node = 0;
    // The clip that scales it, at its first key that does. nullopt: its rest does.
    std::optional<std::uint32_t> clip;
    // Of its three, the one farthest from 1.
    float factor = 1.0F;
};
// Every scale farther from 1 than tolerance: the nodes at rest in their order,
// then the nodes of each clip.
[[nodiscard]] std::vector<ScaledNode> FindScaled(const ModelData& model, float tolerance);

// Where a bone is at rest, in the model space of each of two models.
struct SharedBone final {
    // In the first.
    std::uint32_t node = 0;
    Math::Vec3 at{};
    Math::Vec3 otherAt{};
};
// The bones of model that other has a node of the same name for, in the order of
// model's nodes.
[[nodiscard]] std::vector<SharedBone> RestDifference(const ModelData& model, const ModelData& other);

} // namespace GYO::Engine::Model
