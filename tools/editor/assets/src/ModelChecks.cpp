#include "editor/assets/Checks.hpp"

#include "editor/assets/FbxPaths.hpp"
#include "editor/assets/Motion.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/base/Error.hpp"
#include "engine/model/FbxFacts.hpp"
#include "engine/model/FbxLoader.hpp"
#include "engine/model/Measure.hpp"
#include "engine/model/Retarget.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <span>
#include <type_traits>
#include <utility>

namespace editor::assets {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Model = GYO::Engine::Model;

// But for what an exporter rounds off, as the games have it (game-contract 2.4, unscaled).
constexpr float kUnscaled = 1e-4F;

Problem Wrong(Phrase message, const Severity severity = Severity::Error, std::string detail = {}) {
    return {.severity = severity, .message = std::move(message), .detail = std::move(detail)};
}

// None, with why.
std::optional<Model::ModelData> Load(const std::string_view fbx, std::string& why) {
    Asset::LoadContext context(Asset::AssetId("incoming"), "incoming", Model::FbxLoader::kDefaultMaxBytes);
    auto model = Model::FbxLoader().Load(std::as_bytes(std::span(fbx.data(), fbx.size())), {.textures = false, .tangents = false}, context);
    if (model) return std::move(*model);
    why = Base::Describe(model.error());
    return std::nullopt;
}

// To a thousandth, without what says nothing.
std::string Number(const double value) {
    std::array<char, 32> text{};
    const auto written = std::to_chars(text.data(), text.data() + text.size(), std::round(value * 1000) / 1000);
    return {text.data(), written.ptr};
}

template <class T>
bool IsSame(const std::vector<T>& one, const std::vector<T>& other) {
    static_assert(std::is_trivially_copyable_v<T>); // numbers alone, with nothing between them
    return one.size() == other.size() && (one.empty() || std::memcmp(one.data(), other.data(), one.size() * sizeof(T)) == 0);
}

// Byte for byte, as both are of one file read by one program.
bool IsSame(const Model::ModelData& one, const Model::ModelData& other) {
    const auto isNode = [](const Model::Node& a, const Model::Node& b) { return a.name == b.name && a.parent == b.parent && std::memcmp(&a.rest, &b.rest, sizeof a.rest) == 0; };
    const auto isSkin = [](const Model::Skin& a, const Model::Skin& b) { return IsSame(a.joints, b.joints) && IsSame(a.inverseBindMatrices, b.inverseBindMatrices); };
    const auto isMesh = [](const Model::Mesh& a, const Model::Mesh& b) {
        return a.name == b.name && a.node == b.node && a.material == b.material && a.skin == b.skin && IsSame(a.positions, b.positions) && IsSame(a.normals, b.normals) &&
               IsSame(a.uvs, b.uvs) && IsSame(a.indices, b.indices) && IsSame(a.vertexJoints, b.vertexJoints) && IsSame(a.vertexWeights, b.vertexWeights);
    };
    return one.materials == other.materials && one.clips.size() == other.clips.size() && std::ranges::equal(one.nodes, other.nodes, isNode) &&
           std::ranges::equal(one.skins, other.skins, isSkin) && std::ranges::equal(one.meshes, other.meshes, isMesh);
}

// Both as seen from the folder they have in common: "models/Maw.fbx" and "textures/Skin.png".
std::pair<std::string, std::string> SideBySide(std::string_view one, std::string_view other) {
    for (std::size_t end = one.find('/'); end != std::string_view::npos && other.starts_with(one.substr(0, end + 1)); end = one.find('/')) {
        one.remove_prefix(end + 1);
        other.remove_prefix(end + 1);
    }
    return {std::string(one), std::string(other)};
}

void CheckScale(const Model::ModelData& model, Problems& problems) {
    std::vector<bool> isSeen = Model::BonesOf(model);
    for (const Model::Mesh& mesh : model.meshes) isSeen[mesh.node] = true;
    for (std::size_t node = 0; node < model.nodes.size(); ++node) { // and what they hang from, as an armature
        for (std::uint32_t at = model.nodes[node].parent; isSeen[node] && at != Model::kNoParent; at = model.nodes[at].parent) isSeen[at] = true;
    }
    std::vector<Model::ScaledNode> scaled = Model::FindScaled(model, kUnscaled);
    std::erase_if(scaled, [](const Model::ScaledNode& one) { return one.clip.has_value(); }); // it is to have none
    if (scaled.empty()) return;
    // A camera or a lamp is scaled along with the rest, and is not what has to be put right.
    std::ranges::stable_partition(scaled, [&](const Model::ScaledNode& one) { return isSeen[one.node]; });
    const std::string more = scaled.size() == 1 ? "" : "_more";
    problems.push_back(Wrong({"asset.scaled" + more, {{"node", model.nodes[scaled.front().node].name}, {"scale", Number(scaled.front().factor)}, {"more", std::to_string(scaled.size() - 1)}}}));
}

// What each picture is told by: from where the model is to where it is to be.
void CheckPictures(const Model::ModelData& model, const Model::FbxFacts& facts, const AssetKind& kind, const std::string_view owner, const std::string& path,
                   Problems& problems, std::vector<NamedPicture>& into) {
    std::set<std::string, std::less<>> embedded(facts.embedded.begin(), facts.embedded.end());
    const auto nameOf = [](const std::string_view written) { return std::string(written.substr(written.find_last_of("/\\") + 1)); };
    for (const std::string& written : embedded) problems.push_back(Wrong({"asset.embedded", {{"file", nameOf(written)}}}));
    std::set<std::string> said;
    for (std::size_t index = 0; index < model.materials.size(); ++index) {
        for (const Model::FbxPicture& one : facts.pictures[index]) {
            if (embedded.contains(one.path) || !said.insert((one.isBaseColor ? "" : "*") + one.path).second) continue;
            const std::string file = nameOf(one.path);
            if (!one.isBaseColor) {
                problems.push_back(Wrong({"asset.other_picture", {{"file", file}}}));
                continue;
            }
            const auto found = Asset::ResolveReferencePath(path, one.path);
            if (kind.pictures && found && OwnerIn(kind.pictures->path, *found) == owner) {
                into.push_back({one.path, *found});
                continue;
            }
            // The game has PNGs alone: another is not to be put there first as it is.
            const std::string png = file.substr(0, file.find_last_of('.')) + ".png";
            const std::string to = kind.pictures ? PlaceOf(*kind.pictures, owner, png, {}).path : png;
            const auto [fbx, beside] = SideBySide(path, to);
            problems.push_back(Wrong({"asset.picture_place", {{"at", one.path}, {"model", fbx}, {"to", beside}}}));
            if (kind.pictures && !file.empty()) into.push_back({one.path, to}); // one of no name is nowhere to be looked for
        }
    }
}

} // namespace

Checked CheckModel(const std::string_view fbx, const AssetKind& kind, const std::string_view owner, const std::string& path) {
    Problems problems = CheckSize(fbx.size(), MostBytesOf(AssetHolds::Model, false));
    if (HasErrorIn(problems, {})) return {.problems = std::move(problems)};
    std::string why;
    const auto model = Load(fbx, why);
    const auto facts = Model::ReadFbxFacts(std::as_bytes(std::span(fbx.data(), fbx.size())));
    if (!model || !facts) {
        problems.push_back(Wrong({"asset.not_fbx", {}}, Severity::Error, model ? Base::Describe(facts.error()) : why));
        return {.problems = std::move(problems)};
    }
    ModelFacts is;
    const ModelRules& rules = kind.rules;
    if (rules.isUnscaled) CheckScale(*model, problems);
    if (facts->isAnimated || !model->clips.empty()) {
        problems.push_back(Wrong({"asset.animated", {{"count", std::to_string(std::max(model->clips.size(), std::size_t{1}))}}}));
    }
    std::vector<NamedPicture> pictures;
    CheckPictures(*model, *facts, kind, owner, path, problems, pictures);
    if (rules.hasBones && std::ranges::none_of(Model::BonesOf(*model), std::identity{})) problems.push_back(Wrong({"asset.no_bones", {}}));
    std::map<std::string_view, int> names;
    for (const Model::Node& node : model->nodes) {
        if (!node.name.empty() && ++names[node.name] == 2) problems.push_back(Wrong({"asset.node_twice", {{"node", node.name}}}));
    }
    if (rules.ground) {
        const double lowest = BoundsOf(*model, PoseOf(*model, nullptr, 0, Model::Wrap::Clamp)).minimum.y;
        if (std::abs(lowest) > *rules.ground) problems.push_back(Wrong({"asset.off_ground", {{"height", Number(lowest)}}}, Severity::Warning));
    }
    for (const ModelRules::Node& node : rules.nodes) {
        if (!model->FindNode(node.name)) problems.push_back({.severity = Severity::Warning, .message = node.without});
    }

    // The loader has read it, so its nodes are not one in the other without end.
    auto without = BlankPaths(fbx);
    if (!without) {
        problems.push_back(Wrong({"asset.not_fbx", {}}, Severity::Error, "its nodes do not go through to the end"));
        return {.problems = std::move(problems), .pictures = std::move(pictures)};
    }
    for (const std::string& name : without->named) problems.push_back(Wrong({"asset.account_name", {{"name", name}}}));
    if (HasErrorIn(problems, {})) return {.problems = std::move(problems), .pictures = std::move(pictures)};
    is.paths = without->count;
    if (is.paths > 0) {
        const auto after = Load(without->bytes, why);
        const auto again = BlankPaths(without->bytes);
        if (!after || !IsSame(*model, *after) || !again || again->count > 0) {
            problems.push_back(Wrong({"asset.not_fbx", {}}, Severity::Error, "it is another model without the computer's places"));
            return {.problems = std::move(problems)};
        }
    }
    return {.bytes = std::move(without->bytes), .problems = std::move(problems), .model = is, .pictures = std::move(pictures)};
}

Problems CheckMoves(const Model::ModelData& before, const Model::ModelData& after, const std::vector<NamedClips>& clips) {
    Problems problems;
    std::set<std::string_view> gone;
    for (const NamedClips& file : clips) {
        const auto was = Model::BindClip(file.clips->nodes, before);
        if (!was) continue; // it did not move this one before either
        if (const auto bound = Model::BindClip(file.clips->nodes, after); !bound) {
            const bool isOther = bound.error().code == Model::RetargetCode::OtherParent;
            problems.push_back(Wrong({isOther ? "asset.hangs_elsewhere" : "asset.bone_unknown", {{"node", bound.error().detail}, {"clips", file.name}}}));
            continue;
        }
        for (const Model::AnimationClip& clip : file.clips->clips) {
            for (const Model::Track& track : clip.tracks) {
                const std::string& name = file.clips->nodes[track.node].name;
                if (!before.FindNode(name) || after.FindNode(name) || !gone.insert(name).second) continue;
                problems.push_back(Wrong({"asset.node_gone", {{"node", name}, {"clips", file.name}}}, Severity::Warning));
            }
        }
    }
    return problems;
}

} // namespace editor::assets
