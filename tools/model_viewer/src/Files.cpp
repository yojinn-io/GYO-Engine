#include "model_viewer/Files.hpp"

#include "FileAccess.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/model/FbxLoader.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <utility>
#include <vector>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace Asset = GYO::Engine::Asset;
namespace Audio = GYO::Engine::Audio;
namespace Model = GYO::Engine::Model;

std::string Fixed(const double value) {
    std::array<char, 64> text{};
    std::snprintf(text.data(), text.size(), "%.3f", value);
    return text.data();
}

std::string NameOrIndex(const std::string& name, const std::size_t index) {
    return name.empty() ? "#" + std::to_string(index) : name;
}

// A loader called directly: the id is only for its messages, the file name for the references it declares.
Asset::LoadContext ContextFor(const std::string& path, const std::size_t bytes) {
    const std::size_t slash = path.find_last_of('/');
    return Asset::LoadContext(Asset::AssetId("model_viewer.file"), slash == std::string::npos ? path : path.substr(slash + 1),
                              bytes);
}

} // namespace

bool EndsWith(const std::string_view path, const std::string_view suffix) noexcept {
    if (path.size() < suffix.size()) return false;
    return std::equal(suffix.begin(), suffix.end(), path.end() - static_cast<std::ptrdiff_t>(suffix.size()),
                      [](const char a, const char b) {
                          return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
                      });
}

PathKind ClassifyPath(const std::string_view path) {
    if (EndsWith(path, kDocumentSuffix)) return PathKind::Document;
    if (EndsWith(path, kModelSuffix)) return PathKind::Model;
    return PathKind::Unknown;
}

Result<Model::ModelData> LoadModel(const std::string& path) {
    auto bytes = detail::ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    const Model::FbxLoader loader;
    Asset::LoadContext context = ContextFor(path, bytes->size());
    auto model = loader.Load(*bytes, {.meshes = true, .textures = false, .tangents = false}, context);
    if (!model) {
        return Base::Err(Error::Make(ErrorCode::InvalidModel, "the FBX loader refuses the model",
                                     Base::CauseDetail(model.error(), path)));
    }
    return std::move(model).value();
}

std::string DescribeModel(const Model::ModelData& model) {
    std::string out = "nodes: " + std::to_string(model.nodes.size()) + "\n";
    // Parents precede their children (ModelData.hpp), so a depth is known before any child needs it.
    std::vector<std::size_t> depth(model.nodes.size(), 0);
    for (std::size_t index = 0; index < model.nodes.size(); ++index) {
        const Model::Node& node = model.nodes[index];
        if (node.parent != Model::kNoParent) depth[index] = depth[node.parent] + 1;
        out += std::string(2 * (depth[index] + 1), ' ') + NameOrIndex(node.name, index) + "\n";
    }
    out += "meshes: " + std::to_string(model.meshes.size()) + "\n";
    for (std::size_t index = 0; index < model.meshes.size(); ++index) {
        const Model::Mesh& mesh = model.meshes[index];
        const std::size_t joints = mesh.skin == Model::kNoSkin ? 0 : model.skins[mesh.skin].joints.size();
        const std::string material = mesh.material == Model::kNoMaterial
                                         ? std::string("none")
                                         : NameOrIndex(model.materials[mesh.material].name, mesh.material);
        out += "  " + NameOrIndex(mesh.name, index) + ": " + std::to_string(mesh.positions.size()) + " vertices, " +
               std::to_string(mesh.indices.size() / 3) + " triangles, " + std::to_string(joints) + " joints, node " +
               NameOrIndex(model.nodes[mesh.node].name, mesh.node) + ", material " + material + "\n";
    }
    out += "materials: " + std::to_string(model.materials.size()) + "\n";
    for (std::size_t index = 0; index < model.materials.size(); ++index) {
        const Model::Material& material = model.materials[index];
        const auto& color = material.baseColor;
        out += "  " + NameOrIndex(material.name, index) + ": base color " + Fixed(color[0]) + " " + Fixed(color[1]) +
               " " + Fixed(color[2]) + " " + Fixed(color[3]) + "\n";
    }
    out += "clips: " + std::to_string(model.clips.size()) + "\n";
    for (const Model::AnimationClip& clip : model.clips) {
        out += "  " + clip.name + ": " + Fixed(clip.duration) + " s, " + std::to_string(clip.tracks.size()) + " tracks\n";
    }
    return out;
}

Result<Audio::Clip> LoadSound(const std::string& path) {
    auto bytes = detail::ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    const Audio::WavLoader loader;
    Asset::LoadContext context = ContextFor(path, bytes->size());
    auto clip = loader.Load(*bytes, {}, context);
    if (!clip) {
        return Base::Err(Error::Make(ErrorCode::InvalidSound, "the WAV loader refuses the sound",
                                     Base::CauseDetail(clip.error(), path)));
    }
    return std::move(clip).value();
}

} // namespace model_viewer
