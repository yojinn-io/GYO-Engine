#pragma once

#include "voxel_map_editor/NavBake.hpp"

#include "plugins/recast/WalkableSurface.hpp"

namespace voxel_map_editor {

// What the author reads when Recast gives no surface, or one cut the second way only: where, in metres, and what to do
// about it. Apart from BakeNav because no map is known that both ways fail on, so a test cannot get there through a bake.
[[nodiscard]] Error SurfaceRefusal(const GYO::Plugins::Recast::RecastError& cause, const NavVoxel& voxel, GYO::Engine::Navigation::NavTileKey tile);
[[nodiscard]] std::string FallbackNote(const GYO::Plugins::Recast::RecastError& cause, const NavVoxel& voxel,
                                       GYO::Engine::Navigation::NavTileKey tile);

} // namespace voxel_map_editor
