#include "object_fps_pvp/character/BodyModel.hpp"

#include "character/ModelFiles.hpp"

#include "engine/animation_model/Binding.hpp"
#include "engine/animation_model/BoneMasks.hpp"
#include "engine/base/Error.hpp"
#include "engine/model/Animation.hpp"

#include <algorithm>
#include <cmath>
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
    const std::vector<bool> bones = BonesOf(body);
    const std::vector<Math::Matrix4> from = RestNodes(library), to = RestNodes(body);
    const auto at = [](const Math::Matrix4& m) { return Math::Vec3{m.values[12], m.values[13], m.values[14]}; };
    bool shared = false;
    RestFit fit;
    for (std::size_t i = 0; i < body.nodes.size(); ++i) {
        if (!bones[i]) continue;
        const std::optional<std::uint32_t> source = library.FindNode(body.nodes[i].name);
        if (!source) continue;
        shared = true;
        const Math::Vec3 a = at(from[*source]), b = at(to[i]);
        if (!fit.elsewhere && !(Math::Length(b - a) <= kSamePlace)) fit.elsewhere = body.nodes[i].name;
        if (!fit.scale && a.y > kOffGround && b.y > kOffGround) fit.scale = b.y / a.y;
    }
    if (shared && !fit.elsewhere) fit.scale = 1.0F;
    return fit;
}

} // namespace

std::vector<bool> BonesOf(const Model::ModelData& model) {
    std::vector<bool> joints(model.nodes.size(), false);
    for (const Model::Skin& skin : model.skins) {
        for (const std::uint32_t joint : skin.joints) joints[joint] = true;
    }
    std::vector<bool> bones = joints;
    for (std::uint32_t joint = 0; joint < joints.size(); ++joint) {
        if (!joints[joint]) continue;
        std::uint32_t above = model.nodes[joint].parent;
        while (above != Model::kNoParent && !joints[above]) above = model.nodes[above].parent;
        if (above == Model::kNoParent) continue;
        for (std::uint32_t between = model.nodes[joint].parent; between != above; between = model.nodes[between].parent) bones[between] = true;
    }
    return bones;
}

std::vector<Math::Matrix4> RestNodes(const Model::ModelData& model) {
    std::vector<Model::LocalTransform> rest(model.nodes.size());
    Model::RestPose(model.nodes, rest);
    std::vector<Math::Matrix4> nodes(model.nodes.size());
    Model::ComputeModelSpace(model.nodes, rest, nodes);
    return nodes;
}

std::vector<std::vector<Math::Vec3>> PositionsIn(const Model::ModelData& model, const std::vector<Math::Matrix4>& nodes) {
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

std::vector<std::vector<Math::Vec3>> RestPositions(const Model::ModelData& model) { return PositionsIn(model, RestNodes(model)); }

Upright UprightOf(const Model::ModelData& model, const std::vector<Math::Matrix4>& nodes) {
    float minimum = std::numeric_limits<float>::max(), maximum = -minimum;
    for (const std::vector<Math::Vec3>& mesh : PositionsIn(model, nodes)) {
        for (const Math::Vec3& p : mesh) {
            minimum = std::min(minimum, p.y);
            maximum = std::max(maximum, p.y);
        }
    }
    return {minimum, maximum};
}

float RestHeight(const Model::ModelData& model) {
    const Upright rest = UprightOf(model, RestNodes(model));
    return rest.highest - rest.lowest;
}

std::optional<std::string> ScaleRefusal(const Model::ModelData& model) {
    // What an exporter rounds off.
    constexpr float kTolerance = 1e-4F;
    // The factor of a scale farthest from 1; nullopt: they are all 1.
    const auto offOne = [](const Math::Vec3& scale) -> std::optional<float> {
        const auto [low, high] = std::minmax({scale.x, scale.y, scale.z});
        const float farthest = 1.0F - low > high - 1.0F ? low : high;
        return std::fabs(farthest - 1.0F) > kTolerance ? std::optional<float>{farthest} : std::nullopt;
    };
    std::string first;
    std::size_t scaled = 0;
    for (const Model::Node& node : model.nodes) {
        const auto off = offOne(node.rest.scale);
        if (off && scaled++ == 0) first = "node \"" + node.name + "\" has scale " + Written(*off);
    }
    if (scaled > 0) {
        return first + ", it must be 1" + (scaled > 1 ? " (" + std::to_string(scaled) + " nodes are scaled)" : "") +
               ": in Blender, select the object, apply its scale (Ctrl+A, Scale), then export the FBX with Scale 1.0 and Apply Scalings \"FBX All\"";
    }
    for (const Model::AnimationClip& clip : model.clips) {
        for (const Model::Track& track : clip.tracks) {
            for (const Math::Vec3& key : track.scale.values) {
                if (const auto off = offOne(key)) {
                    return "the clip \"" + clip.name + "\" scales the node \"" + model.nodes[track.node].name + "\" to " + Written(*off) +
                           ", it must stay 1: take the scale keys out of the animation";
                }
            }
        }
    }
    return std::nullopt;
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
