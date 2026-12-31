#include "editor/assets/Shown.hpp"

#include "editor/assets/Motion.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/base/Error.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/FbxLoader.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <set>
#include <span>
#include <utility>

namespace editor::assets {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Audio = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace Image = GYO::Engine::Image;
namespace Model = GYO::Engine::Model;

template <class Loader>
Result<typename Loader::Output> Load(const std::string_view bytes, const typename Loader::Settings& settings = {}) {
    Asset::LoadContext context(Asset::AssetId("shown"), "shown", Loader::kDefaultMaxBytes);
    auto loaded = Loader().Load(std::as_bytes(std::span(bytes.data(), bytes.size())), settings, context);
    if (loaded) return std::move(*loaded);
    return Base::Err(Error::Make(ErrorCode::InvalidFormat, "the game cannot read it", std::string(ToString(loaded.error().code)) + " " + loaded.error().detail));
}

} // namespace

Result<ShownModel> ReadModel(const std::string_view bytes, const std::string& path) {
    auto model = Load<Model::FbxLoader>(bytes, {.textures = false, .tangents = false});
    if (!model) return Base::Err(std::move(model).error());
    ShownModel shown;
    shown.bounds = BoundsOf(*model, PoseOf(*model, nullptr, 0, Model::Wrap::Clamp));
    std::set<std::uint32_t> bones;
    for (const Model::Mesh& mesh : model->meshes) {
        shown.triangles += mesh.indices.size() / 3;
        if (mesh.skin != Model::kNoSkin) bones.insert(model->skins[mesh.skin].joints.begin(), model->skins[mesh.skin].joints.end());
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

double LoudestOf(const Audio::Clip& clip) {
    const auto view = clip.View();
    const auto samples = view.samples;
    std::size_t loudest = 0;
    for (std::size_t at = 1; at < samples.size(); ++at) {
        if (std::abs(static_cast<int>(samples[at])) > std::abs(static_cast<int>(samples[loudest]))) loudest = at;
    }
    return samples.empty() ? 0 : static_cast<double>(loudest * view.frames / samples.size()) / Audio::kSampleRate;
}

std::vector<WavePart> WaveOf(const Audio::Clip& clip, const std::size_t parts, const double from, const double to) {
    const auto all = clip.View().samples;
    std::vector<WavePart> wave;
    if (all.empty() || parts == 0) return wave;
    const auto at = [&](const double share) { return std::min(static_cast<std::size_t>(std::clamp(share, 0.0, 1.0) * static_cast<double>(all.size())), all.size()); };
    const std::size_t begin = std::min(at(from), all.size() - 1);
    const auto samples = all.subspan(begin, std::max(at(to), begin + 1) - begin);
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
