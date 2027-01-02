#include "object_fps_pvp/character/BodyModel.hpp"

#include "character/ModelFiles.hpp"

#include "engine/animation_model/Binding.hpp"
#include "engine/animation_model/BoneMasks.hpp"
#include "engine/base/Error.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/Measure.hpp"

#include <algorithm>
#include <limits>
#include <string>
#include <utility>

namespace object_fps_pvp::character {

namespace AnimationModel = GYO::Engine::AnimationModel;
namespace Base = GYO::Engine::Base;

namespace {

struct RestFit final {
    // How much larger the body is than the skeleton its clips were made on. 1 when the bones both have stand at the same
    // places at rest; else the ratio of the heights of the first such bone, in the body's order, that is off the ground in
    // both. No bone is known by its name: skeletons call their hips differently. nullopt: no such bone.
    std::optional<float> scale;
    // LibraryBinding::elsewhere.
    std::optional<std::string> elsewhere;
};
RestFit FitAtRest(const Model::ModelData& library, const Model::ModelData& body) {
    // The same pose, but for what an exporter rounds off.
    constexpr float kSamePlace = 1e-4F;
    // Lower, a root on the ground: how much larger one is does not show in it.
    constexpr float kOffGround = 0.01F;
    const std::vector<Model::SharedBone> shared = Model::RestDifference(body, library);
    RestFit fit;
    for (const Model::SharedBone& bone : shared) {
        if (!fit.elsewhere && !(Math::Length(bone.at - bone.otherAt) <= kSamePlace)) fit.elsewhere = body.nodes[bone.node].name;
        if (!fit.scale && bone.otherAt.y > kOffGround && bone.at.y > kOffGround) fit.scale = bone.at.y / bone.otherAt.y;
    }
    if (!shared.empty() && !fit.elsewhere) fit.scale = 1.0F;
    return fit;
}

} // namespace

std::vector<std::vector<Math::Vec3>> RestPositions(const Model::ModelData& model) {
    const std::vector<Math::Matrix4> nodes = RestNodes(model);
    std::vector<std::vector<Math::Vec3>> meshes;
    for (const Model::Mesh& mesh : model.meshes) {
        std::vector<Math::Vec3>& placed = meshes.emplace_back();
        for (std::size_t v = 0; v < mesh.positions.size(); ++v) {
            if (mesh.skin == Model::kNoSkin) {
                placed.push_back(Math::TransformPoint(nodes[mesh.node], mesh.positions[v]));
                continue;
            }
            const Model::Skin& skin = model.skins[mesh.skin];
            Math::Vec3 p{};
            for (std::size_t w = 0; w < 4; ++w) {
                const float weight = mesh.vertexWeights[v][w];
                if (weight == 0.0F) continue;
                const std::uint16_t joint = mesh.vertexJoints[v][w];
                const Math::Matrix4 m = Math::Multiply(nodes[skin.joints[joint]], skin.inverseBindMatrices[joint]);
                p = p + Math::TransformPoint(m, mesh.positions[v]) * weight;
            }
            placed.push_back(p);
        }
    }
    return meshes;
}

float RestHeight(const Model::ModelData& model) {
    float minimum = std::numeric_limits<float>::max(), maximum = -minimum;
    for (const std::vector<Math::Vec3>& mesh : RestPositions(model)) {
        for (const Math::Vec3& p : mesh) {
            minimum = std::min(minimum, p.y);
            maximum = std::max(maximum, p.y);
        }
    }
    return maximum - minimum;
}

std::optional<std::string> ScaleRefusal(const Model::ModelData& model) {
    // What an exporter rounds off.
    constexpr float kTolerance = 1e-4F;
    const std::vector<Model::ScaledNode> scaled = Model::FindScaled(model, kTolerance);
    if (scaled.empty()) return std::nullopt;
    const Model::ScaledNode& first = scaled.front();
    const std::string& node = model.nodes[first.node].name;
    if (first.clip) {
        return "the clip \"" + model.clips[*first.clip].name + "\" scales the node \"" + node + "\" to " + Written(first.factor) +
               ", it must stay 1: take the scale keys out of the animation";
    }
    const auto atRest = std::ranges::count_if(scaled, [](const Model::ScaledNode& one) { return !one.clip; });
    return "node \"" + node + "\" has scale " + Written(first.factor) + ", it must be 1" +
           (atRest > 1 ? " (" + std::to_string(atRest) + " nodes are scaled)" : "") +
           ": in Blender, select the object, apply its scale (Ctrl+A, Scale), then export the FBX with Scale 1.0 and Apply Scalings \"FBX All\"";
}

std::optional<LibraryBinding> BindLibrary(const Model::ModelData& library, const Model::ModelData& body, std::string& error) {
    error.clear();
    auto bound = Model::BindByName(library.nodes, body.nodes);
    if (!bound) {
        error = "binding the nodes: " + Base::Describe(bound.error());
        return std::nullopt;
    }
    const std::vector<bool> bones = BonesOf(body);
    std::vector<std::string> still;
    for (std::size_t i = 0; i < bones.size(); ++i) {
        if (!bones[i]) still.push_back(body.nodes[i].name);
    }
    // Every body node the library animates, or one that may stay still (a library of another skeleton stops here instead
    // of leaving the body still).
    if (auto covered = AnimationModel::CheckCoverage(*bound, body.nodes, still); !covered) {
        error = "the nodes: " + Base::Describe(covered.error());
        return std::nullopt;
    }
    RestFit fit = FitAtRest(library, body);
    if (!fit.scale) {
        error = "it and the body share no bone off the ground: how much larger one is cannot be told";
        return std::nullopt;
    }
    LibraryBinding binding{std::move(bound->bindings), {}, std::move(fit.elsewhere)};
    binding.settings.translationScale = *fit.scale;
    return binding;
}

void ModelSpace(const BodyModel& model, const std::vector<Model::LocalTransform>& local, std::vector<Math::Matrix4>& out) {
    out.resize(model.body->nodes.size());
    Model::ComputeModelSpace(model.body->nodes, local, out);
}

} // namespace object_fps_pvp::character
