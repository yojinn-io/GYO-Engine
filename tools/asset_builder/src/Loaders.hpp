#pragma once

#include "asset_builder/Error.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/model/ModelData.hpp"

#include <cstddef>
#include <span>

// Reading a registered file as the game reads it, through the loaders of the Engine's Modules: "sound" with the audio
// Module's WavLoader, "model" with the model Module's FbxLoader under the entry's settings. The builder links these
// two only; another type is registered by the catalog's rules alone.
namespace asset_builder::detail {

// The entry's file bytes load as its type's loader loads them, and the entry's format is the loader's. Types without
// a loader here pass. The error has the code given and names the loader's failure.
[[nodiscard]] Result<void> CheckAsLoaded(const GYO::Engine::Asset::CatalogEntry& entry, std::span<const std::byte> bytes,
                                         ErrorCode code);

// The model the entry's file is, as FbxLoader loads it under the entry's settings.
[[nodiscard]] Result<GYO::Engine::Model::ModelData> LoadModel(const GYO::Engine::Asset::CatalogEntry& entry,
                                                              std::span<const std::byte> bytes, ErrorCode code);

} // namespace asset_builder::detail
