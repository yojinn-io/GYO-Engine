#pragma once

// A model and the clips that pose it, as the Match and the Client both use it: the players' (CharacterRig) and a monster's
// (MonsterModel). A model is as large in the game as it is made, its origin at the feet and its front to +Z.

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/model/Retarget.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::character {

namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

struct BodyModel {
    // The model and its catalog id (a Client draws the store's copy of the same file: its node order is this one).
    std::shared_ptr<const Model::ModelData> body;
    std::string bodyAssetId;
    // Each retargeted onto the model once.
    std::vector<Model::AnimationClip> clips;
};

// The bones of the model, by node: the nodes a skin moves, and those between two of them (one with no vertex of its own
// still carries what hangs from it).
[[nodiscard]] std::vector<bool> BonesOf(const Model::ModelData& model);

// Every node's model-space matrix in the pose the file gives the model.
[[nodiscard]] std::vector<Math::Matrix4> RestNodes(const Model::ModelData& model);
// Every vertex of each mesh of the model in a pose (its nodes in model space), where render draws it (model.zh-Hant.md 2.1);
// RestPositions: in the pose the file gives it.
[[nodiscard]] std::vector<std::vector<Math::Vec3>> PositionsIn(const Model::ModelData& model, const std::vector<Math::Matrix4>& nodes);
[[nodiscard]] std::vector<std::vector<Math::Vec3>> RestPositions(const Model::ModelData& model);
// How low and how high they are in a pose.
struct Upright final {
    float lowest = 0.0F;
    float highest = 0.0F;
};
[[nodiscard]] Upright UprightOf(const Model::ModelData& model, const std::vector<Math::Matrix4>& nodes);
// Its height in the pose the file gives it, from its lowest vertex to its highest.
[[nodiscard]] float RestHeight(const Model::ModelData& model);

// Why the game does not take a model: a node of it is scaled, or a clip scales one. nullopt: every scale is 1. A model is as
// large in the game as it is made; a scaled node would carry its scale to what hangs from it.
[[nodiscard]] std::optional<std::string> ScaleRefusal(const Model::ModelData& model);

struct LibraryBinding final {
    std::vector<Model::JointBinding> bindings;
    Model::RetargetSettings settings;
    // The first bone, in the body's order, that the library has elsewhere at rest. nullopt: both have the same rest pose.
    std::optional<std::string> elsewhere;
};
// An animation library bound to a body, node by node of one name. Nodes that are no bones are bound too: a clip may move
// what a hand holds; they may also stay still (every one that is no bone of a skin, nor between two). The clips'
// translations are multiplied by how much larger the body is than the library's skeleton: 1 when both have the same rest
// pose. nullopt with error: two nodes of one name, a bone the library does not move, how much larger not to be told.
[[nodiscard]] std::optional<LibraryBinding> BindLibrary(const Model::ModelData& library, const Model::ModelData& body, std::string& error);

// Every node's model-space matrix of a local pose.
void ModelSpace(const BodyModel& model, const std::vector<Model::LocalTransform>& local, std::vector<Math::Matrix4>& out);

} // namespace object_fps_pvp::character
