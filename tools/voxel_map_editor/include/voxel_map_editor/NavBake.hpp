#pragma once

#include "voxel_map_editor/Grid.hpp"

#include "engine/math/geometry/Aabb.hpp"
#include "engine/navigation/NavMeshDocument.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Baking where a body can walk on a map (docs/architecture/target/v2/navigation.zh-Hant.md, "The tool"): the map's
// collision boxes and the author's extra solids into the navigation Module's gyo.nav_mesh and gyo.nav_tile. The Module
// is the only validator: what is written was read back with it.
//
// What a bake promises: a body of the baked size moving straight along any line on the surface, lifted by one step,
// touches no solid.
namespace voxel_map_editor {

// Every index names the version that wrote it; raise it when the same map and settings would bake to other data.
inline constexpr std::string_view kNavBuildVersion = "voxel_map_editor nav 2";
inline constexpr std::string_view kNavIndexFile = "nav.json";
inline constexpr std::string_view kNavTileDirectory = "tiles";

// The size of the cells the bake works in, in metres.
struct NavVoxel final {
    double size = 0.0;
    double height = 0.0;
};

// A map's settings (<map>.nav.json): what the map itself does not say.
struct NavSettings final {
    // Names in the body table. This version bakes one.
    std::vector<std::string> bodies;
    NavVoxel voxel;
    // Solid boxes besides the map's, in the world: the ground a game draws itself, objects that never move.
    std::vector<GYO::Engine::Math::Aabbd> solids;
};

// InvalidNavSettings otherwise, with the path of the offending value.
[[nodiscard]] Result<NavSettings> ParseNavSettings(std::string_view text);
[[nodiscard]] Result<std::vector<GYO::Engine::Navigation::NavBody>> ParseNavBodies(std::string_view text);

// What one body's surface is baked from.
struct NavSource final {
    // The map's and the settings', in the world, their sides on whole voxels. Every top face is a floor.
    std::vector<GYO::Engine::Math::Aabbd> solids;
    NavVoxel voxel;
    GYO::Engine::Navigation::NavBody body;
    GYO::Engine::Navigation::NavTileKey tile;
    std::string mapSha256;
    std::string settingsSha256;
};

// How a tile was cut, as its index says (NavTileEntry::method).
inline constexpr std::string_view kNavUsualMethod = "watershed";
inline constexpr std::string_view kNavFallbackMethod = "monotone";

struct BakedNav final {
    std::string index;
    // Relative to the index's directory: tiles/t_<x>_<z>_<h>.json, h the first 16 hexadecimal digits of its SHA-256.
    std::string tileFile;
    std::string tile;
    std::size_t vertices = 0;
    std::size_t polygons = 0;
    std::size_t floors = 0;
    // For the author: that the tile is not of the usual method, why, and what to do. Empty when it is.
    std::vector<std::string> notes;
};

// BuildRefused for a solid between voxels, when there is nowhere to stand, or when Recast or the Module refuses; what
// is about a place says where, in metres.
[[nodiscard]] Result<BakedNav> BakeNav(const NavSource& source);

// Where the inputs are: a map folder, the map's settings and the game's body table.
struct NavInputs final {
    std::string mapDirectory;
    std::string settings;
    std::string bodies;
};

// ReadFailed, InvalidNavSettings, or BuildRefused for a map the Module refuses or this version does not bake (more than
// one region).
[[nodiscard]] Result<NavSource> ReadNavSource(const NavInputs& inputs);

// Where a body's surface goes in a navigation folder.
[[nodiscard]] std::string NavBodyDirectory(std::string_view navDirectory, std::string_view body);

// The tile, then the index, then the removal of the tiles only the previous index listed, which it gives: a failure on
// the way leaves the previous surface readable. Of those, only files named as BakeNav names a tile are removed.
[[nodiscard]] Result<std::vector<std::string>> SaveNav(const std::string& directory, const BakedNav& baked);

struct NavState final {
    // Why the surface is not what the source bakes to; empty when it is.
    std::vector<std::string> stale;
    // The tiles that are not of the usual method.
    std::vector<std::string> notes;
};

// The surface in directory against source: what it was baked from, the body, the tool's version and the tile's text are
// compared, without baking again. ReadFailed without the files, BuildRefused for files the Module refuses.
[[nodiscard]] Result<NavState> CheckNav(const std::string& directory, const NavSource& source);

} // namespace voxel_map_editor
