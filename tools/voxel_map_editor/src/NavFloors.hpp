#pragma once

#include "voxel_map_editor/Grid.hpp"

#include "engine/navigation/NavMeshDocument.hpp"
#include "plugins/recast/WalkableSurface.hpp"

// Private to the core, and what its tests ask directly.
namespace voxel_map_editor {

// A tile of a surface: its vertices and polygons as they are, and the floors under them, which are the surface's cells joined
// into rectangles where cells of one region lie at one height. BuildRefused when the floors under a polygon and the polygon
// are not the same area, which would be a fault of this tool or of the Plugin, not of the map.
[[nodiscard]] Result<GYO::Engine::Navigation::NavTileDocument> TileOf(GYO::Engine::Navigation::NavTileKey at,
                                                                       const GYO::Plugins::Recast::WalkableSurface& surface);

} // namespace voxel_map_editor
