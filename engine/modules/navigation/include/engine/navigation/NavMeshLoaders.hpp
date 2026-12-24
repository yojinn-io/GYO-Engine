#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/AssetRef.hpp"
#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/navigation/NavMeshDocument.hpp"

// The asset loaders of the baked surface (docs/architecture/target/v2/navigation.zh-Hant.md): type "nav_mesh" for the
// index and "nav_tile" for a tile, format "json". A Product registers them with AssetLoaderRegistry::Register<...>().
// The index declares each tile as a reference by its file (relative to the index's directory), in index order, so
// loading the index loads the whole surface; the Product's catalog lists every tile file. NavMesh::Build then checks
// the tiles against the index.

namespace GYO::Engine::Navigation {

// The index with a reference to each tile, in the order of document.tiles.
struct NavMeshAsset final {
    NavMeshDocument document;
    std::vector<Asset::AssetRef<NavTileDocument>> tiles;
};

} // namespace GYO::Engine::Navigation

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Navigation::NavMeshAsset> {
    static constexpr std::string_view value = "nav_mesh";
};

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Navigation::NavTileDocument> {
    static constexpr std::string_view value = "nav_tile";
};

namespace GYO::Engine::Navigation {

enum class NavMeshLoaderCode : std::uint8_t {
    // The text is not a gyo.nav_mesh this reads (message and detail are ParseNavMesh's).
    NotNavMesh = 1,
    // The entry has settings; this loader takes none.
    BadSettings,
};

enum class NavTileLoaderCode : std::uint8_t {
    // The text breaks a rule ParseNavTile checks (message and detail are its).
    NotNavTile = 1,
    // The entry has settings; this loader takes none.
    BadSettings,
};

[[nodiscard]] constexpr const char* ToString(const NavMeshLoaderCode code) noexcept {
    switch (code) {
    case NavMeshLoaderCode::NotNavMesh: return "NotNavMesh";
    case NavMeshLoaderCode::BadSettings: return "BadSettings";
    }
    return "Unknown";
}

[[nodiscard]] constexpr const char* ToString(const NavTileLoaderCode code) noexcept {
    switch (code) {
    case NavTileLoaderCode::NotNavTile: return "NotNavTile";
    case NavTileLoaderCode::BadSettings: return "BadSettings";
    }
    return "Unknown";
}

// Neither loader takes settings.
struct NavMeshLoaderSettings final {
    friend bool operator==(const NavMeshLoaderSettings&, const NavMeshLoaderSettings&) = default;
};
struct NavTileLoaderSettings final {
    friend bool operator==(const NavTileLoaderSettings&, const NavTileLoaderSettings&) = default;
};

class NavMeshLoader final {
public:
    using Output = NavMeshAsset;
    using Settings = NavMeshLoaderSettings;
    using Code = NavMeshLoaderCode;

    static constexpr std::string_view kTypeName = "nav_mesh";
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = kMaxNavMeshTextBytes;

    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;
    [[nodiscard]] Base::Result<Output, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                        const Settings& settings,
                                                                        Asset::LoadContext& context) const;
};

class NavTileLoader final {
public:
    using Output = NavTileDocument;
    using Settings = NavTileLoaderSettings;
    using Code = NavTileLoaderCode;

    static constexpr std::string_view kTypeName = "nav_tile";
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = kMaxNavTileTextBytes;

    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;
    [[nodiscard]] Base::Result<Output, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                        const Settings& settings,
                                                                        Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<NavMeshLoader>);
static_assert(Asset::AssetLoader<NavTileLoader>);

} // namespace GYO::Engine::Navigation
