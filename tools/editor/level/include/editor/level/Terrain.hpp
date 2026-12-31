#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Saving.hpp"
#include "editor/level/MapShape.hpp"

#include "asset_builder/Registration.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// What a map stands on: a grid of blocks, which is the author's, and the map baked from it, which the game reads. The
// format of both and the bake are the voxel map editor's.
namespace editor::level {

struct Terrain final {
    SavePlan::Write source;
    std::vector<SavePlan::Write> baked; // the parts, then the index that names them
    std::vector<asset_builder::RegistrationRequest> registrations;
    MapShape shape;
};

// How a map's own is written where there is one for each; {id} is the map's.
[[nodiscard]] std::string SourceOf(const NewMap::Terrain& how, std::string_view map);

// One layer of blocks from 0 to the two sizes in metres, its top at height 0. Read back by what the game reads it with.
[[nodiscard]] Result<Terrain> FlatTerrain(const NewMap::Terrain& how, std::string_view map, std::uint32_t width, std::uint32_t depth);

} // namespace editor::level
