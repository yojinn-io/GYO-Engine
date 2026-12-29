#pragma once

#include "asset_builder/Error.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/model/ModelData.hpp"

#include <cstddef>
#include <span>
#include <vector>

// Reading a registered file as the game reads it, through the loaders of the Engine's Modules: "sound" with the audio
// Module's WavLoader, "model" with the model Module's FbxLoader under the entry's settings, "voxel_map" and
// "voxel_region" with the voxel_map Module's loaders, "nav_mesh" and "nav_tile" with the navigation Module's. The builder
// links these only; another type is registered by the catalog's rules alone.
namespace asset_builder::detail {

// The entry's file bytes load as its type's loader loads them, and the entry's format is the loader's: the references
// the loader declared, in its order (none for a type without a loader here, which passes). The error has the code
// given and names the loader's failure.
[[nodiscard]] Result<std::vector<GYO::Engine::Asset::DeclaredReference>> CheckAsLoaded(
    const GYO::Engine::Asset::CatalogEntry& entry, std::span<const std::byte> bytes, ErrorCode code);

// The model the entry's file is, as FbxLoader loads it under the entry's settings.
[[nodiscard]] Result<GYO::Engine::Model::ModelData> LoadModel(const GYO::Engine::Asset::CatalogEntry& entry,
                                                              std::span<const std::byte> bytes, ErrorCode code);

} // namespace asset_builder::detail
