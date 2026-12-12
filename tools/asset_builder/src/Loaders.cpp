#include "Loaders.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/model/FbxLoader.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace asset_builder::detail {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Audio = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace Model = GYO::Engine::Model;

template <class Loader>
Result<void> CheckFormat(const Asset::CatalogEntry& entry, const ErrorCode code) {
    const std::string format = Asset::EffectiveFormat(entry);
    if (std::find(Loader::kFormats.begin(), Loader::kFormats.end(), format) == Loader::kFormats.end()) {
        std::string formats;
        for (const std::string_view each : Loader::kFormats) formats += (formats.empty() ? "." : " or .") + std::string(each);
        return Base::Err(Error::Make(code, "a " + std::string(Loader::kTypeName) + " is " + formats, entry.path));
    }
    return {};
}

template <class Loader>
Result<typename Loader::Output> Load(const Asset::CatalogEntry& entry, const std::span<const std::byte> bytes,
                                     const ErrorCode code) {
    if (auto format = CheckFormat<Loader>(entry, code); !format) return Base::Err(std::move(format).error());
    const Loader loader;
    const std::optional<std::string_view> settingsJson =
        entry.settings ? std::optional<std::string_view>(*entry.settings) : std::nullopt;
    auto settings = loader.ParseSettings(settingsJson);
    if (!settings) {
        return Base::Err(Error::Make(code, "the settings are not the loader's", Base::CauseDetail(settings.error(), entry.path)));
    }
    Asset::LoadContext context(entry.id, entry.path, Loader::kDefaultMaxBytes);
    auto loaded = loader.Load(bytes, *settings, context);
    if (!loaded) {
        return Base::Err(Error::Make(code, "the " + std::string(Loader::kTypeName) + " loader refuses the file",
                                     Base::CauseDetail(loaded.error(), entry.path)));
    }
    return std::move(loaded).value();
}

} // namespace

Result<void> CheckAsLoaded(const Asset::CatalogEntry& entry, const std::span<const std::byte> bytes, const ErrorCode code) {
    if (entry.type == Audio::WavLoader::kTypeName) {
        auto clip = Load<Audio::WavLoader>(entry, bytes, code);
        if (!clip) return Base::Err(std::move(clip).error());
    } else if (entry.type == Model::FbxLoader::kTypeName) {
        auto model = Load<Model::FbxLoader>(entry, bytes, code);
        if (!model) return Base::Err(std::move(model).error());
    }
    return {};
}

Result<Model::ModelData> LoadModel(const Asset::CatalogEntry& entry, const std::span<const std::byte> bytes,
                                   const ErrorCode code) {
    return Load<Model::FbxLoader>(entry, bytes, code);
}

} // namespace asset_builder::detail
