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
inline constexpr std::string_view kNavBuildVersion = "voxel_map_editor nav 3";
inline constexpr std::string_view kNavIndexFile = "nav.json";
inline constexpr std::string_view kNavTileDirectory = "tiles";

// The size of the cells the bake works in, in metres.
struct NavVoxel final {
    double size = 0.0;
    double height = 0.0;
};

// A map's settings (<map>.nav.json, version 2): what the map itself does not say. The game writes them, for only it knows
// how much room its objects take.
struct NavSettings final {
    // Names in the body table, one or more, each once. Each has a surface and a folder of its own.
    std::vector<std::string> bodies;
    NavVoxel voxel;
    // Solid boxes besides the map's, in the world: the ground a game draws itself, objects that stay where they are. In the
    // file each is written before it is turned; here it is turned, and out to whole voxels.
    std::vector<GYO::Engine::Math::Aabbd> solids;
};

// InvalidNavSettings otherwise, with the path of the offending value.
[[nodiscard]] Result<NavSettings> ParseNavSettings(std::string_view text);
[[nodiscard]] Result<std::vector<GYO::Engine::Navigation::NavBody>> ParseNavBodies(std::string_view text);

// How a surface is cut into tiles: as the map is into regions, so a map changed in one region leaves most of it as it was.
struct NavTiling final {
    // In key order, at least one.
    std::vector<GYO::Engine::Navigation::NavTileKey> tiles = {GYO::Engine::Navigation::NavTileKey{}};
    // The corner of tile (0, 0) in x and z, and the side of every tile, in metres. The line between two tiles has to be one
    // between voxels.
    double originX = 0.0;
    double originZ = 0.0;
    double side = 0.0;
};

// What one body's surface is baked from.
struct NavSource final {
    // The map's and the settings', in the world, their sides on whole voxels. Every top face is a floor.
    std::vector<GYO::Engine::Math::Aabbd> solids;
    NavVoxel voxel;
    GYO::Engine::Navigation::NavBody body;
    // Solids where no tile is go with the nearest one.
    NavTiling tiling;
    std::string mapSha256;
    std::string settingsSha256;
};

// How a tile was cut, as its index says (NavTileEntry::method).
inline constexpr std::string_view kNavUsualMethod = "watershed";
inline constexpr std::string_view kNavFallbackMethod = "monotone";

struct BakedTile final {
    // Relative to the index's directory: tiles/t_<x>_<z>_<h>.json, h the first 16 hexadecimal digits of its SHA-256.
    std::string file;
    std::string text;
};

struct BakedNav final {
    std::string index;
    // Those the body can stand in, in key order.
    std::vector<BakedTile> tiles;
    // Of all of them together.
    std::size_t vertices = 0;
    std::size_t polygons = 0;
    std::size_t floors = 0;
    // For the author: which tiles are not of the usual method, why, and what to do. Empty when all are.
    std::vector<std::string> notes;
};

// BuildRefused for a solid or a line between tiles that is between voxels, when there is nowhere to stand, or when Recast or
// the Module refuses; what is about a place says where, in metres.
[[nodiscard]] Result<BakedNav> BakeNav(const NavSource& source);

// Where the inputs are: a map folder, the map's settings and the game's body table.
struct NavInputs final {
    std::string mapDirectory;
    std::string settings;
    std::string bodies;
};

// One for each body the settings name, in their order. ReadFailed, InvalidNavSettings, or BuildRefused for a map the Module
// refuses.
[[nodiscard]] Result<std::vector<NavSource>> ReadNavSources(const NavInputs& inputs);

// Where a body's surface goes in a navigation folder.
[[nodiscard]] std::string NavBodyDirectory(std::string_view navDirectory, std::string_view body);

// The tiles, then the index, then the removal of the tiles only the previous index listed, which it gives: a failure on
// the way leaves the previous surface readable. Of those, only files named as BakeNav names a tile are removed.
[[nodiscard]] Result<std::vector<std::string>> SaveNav(const std::string& directory, const BakedNav& baked);

struct NavState final {
    // Why the surface is not what the source bakes to; empty when it is.
    std::vector<std::string> stale;
    // The tiles that are not of the usual method.
    std::vector<std::string> notes;
};

// The surface in directory against source: what it was baked from, the body, the tool's version and the tiles' texts are
// compared, without baking again. ReadFailed without the files, BuildRefused for files the Module refuses.
[[nodiscard]] Result<NavState> CheckNav(const std::string& directory, const NavSource& source);

} // namespace voxel_map_editor
