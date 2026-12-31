#include "editor/assets/Shown.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/base/Error.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/FbxLoader.hpp"

#include <algorithm>
#include <cstdint>
#include <set>
#include <span>
#include <utility>

namespace editor::assets {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Audio = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace Image = GYO::Engine::Image;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

template <class Loader>
Result<typename Loader::Output> Load(const std::string_view bytes, const typename Loader::Settings& settings = {}) {
    Asset::LoadContext context(Asset::AssetId("shown"), "shown", Loader::kDefaultMaxBytes);
    auto loaded = Loader().Load(std::as_bytes(std::span(bytes.data(), bytes.size())), settings, context);
    if (loaded) return std::move(*loaded);
    return Base::Err(Error::Make(ErrorCode::InvalidFormat, "the game cannot read it", std::string(ToString(loaded.error().code)) + " " + loaded.error().detail));
}

// Where a mesh is in a pose: each of its corners.
template <class Add>
void EachCorner(const Model::ModelData& model, const std::vector<Math::Matrix4>& pose, const Model::Mesh& mesh, const Add& add) {
    if (mesh.skin == Model::kNoSkin) {
        for (const Math::Vec3 corner : mesh.positions) add(Math::TransformPoint(pose[mesh.node], corner));
        return;
    }
    const Model::Skin& skin = model.skins[mesh.skin];
    std::vector<Math::Matrix4> joints(skin.joints.size());
    for (std::size_t i = 0; i < joints.size(); ++i) joints[i] = Math::Multiply(pose[skin.joints[i]], skin.inverseBindMatrices[i]);
    for (std::size_t i = 0; i < mesh.positions.size(); ++i) {
        Math::Vec3 at{};
        float weights = 0;
        for (std::size_t one = 0; one < 4; ++one) {
            const float weight = mesh.vertexWeights[i][one];
            if (weight == 0) continue;
            at = at + Math::TransformPoint(joints[mesh.vertexJoints[i][one]], mesh.positions[i]) * weight;
            weights += weight;
        }
        if (weights > 0) add(at);
    }
}

} // namespace

Result<ShownModel> ReadModel(const std::string_view bytes, const std::string& path) {
    auto model = Load<Model::FbxLoader>(bytes, {.textures = false, .tangents = false});
    if (!model) return Base::Err(std::move(model).error());
    ShownModel shown;
    std::vector<Model::LocalTransform> local(model->nodes.size());
    Model::RestPose(model->nodes, local);
    std::vector<Math::Matrix4> pose(model->nodes.size());
    Model::ComputeModelSpace(model->nodes, local, pose);
    bool isFirst = true;
    std::set<std::uint32_t> bones;
    for (const Model::Mesh& mesh : model->meshes) {
        shown.triangles += mesh.indices.size() / 3;
        if (mesh.skin != Model::kNoSkin) bones.insert(model->skins[mesh.skin].joints.begin(), model->skins[mesh.skin].joints.end());
        EachCorner(*model, pose, mesh, [&](const Math::Vec3 at) {
            if (std::exchange(isFirst, false)) shown.bounds = {at, at};
            Math::Vec3& low = shown.bounds.minimum;
            Math::Vec3& high = shown.bounds.maximum;
            low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)};
            high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
        });
    }
    shown.bones = bones.size();
    for (const Model::Material& material : model->materials) {
        const auto picture = material.baseColorTexture.empty() ? std::nullopt : Asset::ResolveReferencePath(path, material.baseColorTexture);
        shown.pictures.push_back(picture.value_or(std::string()));
    }
    shown.model = std::make_shared<const Model::ModelData>(std::move(*model));
    return shown;
}

Result<std::shared_ptr<const Image::ImageData>> ReadPicture(const std::string_view bytes) {
    auto picture = Load<Image::PngLoader>(bytes);
    if (!picture) return Base::Err(std::move(picture).error());
    return std::make_shared<const Image::ImageData>(std::move(*picture));
}

Result<Audio::Clip> ReadSound(const std::string_view bytes) { return Load<Audio::WavLoader>(bytes); }

std::vector<WavePart> WaveOf(const Audio::Clip& clip, const std::size_t parts) {
    const auto samples = clip.View().samples;
    std::vector<WavePart> wave;
    if (samples.empty() || parts == 0) return wave;
    wave.reserve(parts);
    for (std::size_t part = 0; part < parts; ++part) {
        // One at least, of a sound that is shorter than the parts.
        const std::size_t first = part * samples.size() / parts;
        const std::size_t last = std::max(first + 1, (part + 1) * samples.size() / parts);
        const auto [low, high] = std::minmax_element(samples.data() + first, samples.data() + last);
        wave.push_back({static_cast<float>(*low) / 32768.0F, static_cast<float>(*high) / 32768.0F});
    }
    return wave;
}

} // namespace editor::assets
