#include "engine/navigation/NavMeshLoaders.hpp"

#include <utility>

namespace GYO::Engine::Navigation {

namespace {

std::string_view TextOf(const std::span<const std::byte> bytes) {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

// No settings, or an empty object.
bool NoSettings(const std::optional<std::string_view> settingsJson) { return !settingsJson || *settingsJson == "{}"; }

} // namespace

Base::Result<NavMeshLoaderSettings, Asset::LoaderFailure<NavMeshLoaderCode>> NavMeshLoader::ParseSettings(
    const std::optional<std::string_view> settingsJson) const {
    if (!NoSettings(settingsJson)) {
        return Base::Err(Asset::LoaderFailure<NavMeshLoaderCode>::Make(NavMeshLoaderCode::BadSettings,
                                                                        "a navigation mesh takes no settings"));
    }
    return NavMeshLoaderSettings{};
}

Base::Result<NavMeshAsset, Asset::LoaderFailure<NavMeshLoaderCode>> NavMeshLoader::Load(
    const std::span<const std::byte> bytes, const NavMeshLoaderSettings&, Asset::LoadContext& context) const {
    auto document = ParseNavMesh(TextOf(bytes));
    if (!document) {
        NavigationError error = std::move(document).error();
        return Base::Err(Asset::LoaderFailure<NavMeshLoaderCode>::Make(NavMeshLoaderCode::NotNavMesh,
                                                                        std::move(error.message), std::move(error.detail)));
    }
    NavMeshAsset asset;
    asset.document = std::move(*document);
    asset.tiles.reserve(asset.document.tiles.size());
    for (const NavTileEntry& tile : asset.document.tiles) {
        asset.tiles.push_back(context.ReferencePath<NavTileDocument>(tile.file));
    }
    return asset;
}

Base::Result<NavTileLoaderSettings, Asset::LoaderFailure<NavTileLoaderCode>> NavTileLoader::ParseSettings(
    const std::optional<std::string_view> settingsJson) const {
    if (!NoSettings(settingsJson)) {
        return Base::Err(Asset::LoaderFailure<NavTileLoaderCode>::Make(NavTileLoaderCode::BadSettings,
                                                                           "a navigation tile takes no settings"));
    }
    return NavTileLoaderSettings{};
}

Base::Result<NavTileDocument, Asset::LoaderFailure<NavTileLoaderCode>> NavTileLoader::Load(
    const std::span<const std::byte> bytes, const NavTileLoaderSettings&, Asset::LoadContext&) const {
    auto tile = ParseNavTile(TextOf(bytes));
    if (!tile) {
        NavigationError error = std::move(tile).error();
        return Base::Err(Asset::LoaderFailure<NavTileLoaderCode>::Make(
            NavTileLoaderCode::NotNavTile, std::move(error.message), std::move(error.detail)));
    }
    return std::move(*tile);
}

} // namespace GYO::Engine::Navigation
