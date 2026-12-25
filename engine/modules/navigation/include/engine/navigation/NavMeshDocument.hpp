#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "engine/math/linear/VecInt.hpp"
#include "engine/navigation/NavigationError.hpp"

// The baked walkable surface as data (docs/architecture/target/v2/navigation.zh-Hant.md): gyo.nav_mesh, the index, and
// gyo.nav_tile, its tiles. A tool writes both and this is their only validator. The data is derived from a map and can
// always be baked again, so one version is read and an older file is refused with the version it has.
//
// Coordinates are integers in the index's units (horizontal for x and z, vertical for y) in the map's world: world =
// integer x unit, Y up.

namespace GYO::Engine::Navigation {

inline constexpr std::string_view kNavMeshSchema = "gyo.nav_mesh";
inline constexpr std::string_view kNavTileSchema = "gyo.nav_tile";
inline constexpr std::int64_t kNavMeshVersion = 2;
inline constexpr std::size_t kMaxNavMeshTextBytes = std::size_t{1} << 20;
inline constexpr std::size_t kMaxNavTileTextBytes = std::size_t{16} << 20;
inline constexpr std::int32_t kNavCoordinateLimit = 1 << 20;
inline constexpr std::size_t kMaxNavPolygonVertices = 16;

// The body the surface was baked for. A smaller body may use it; a larger one may touch what it walks past.
struct NavBody final {
    std::string name;
    float radius = 0.0F;
    float height = 0.0F;
    // The height one step goes up or down: whoever follows a path must be able to take it.
    float maxStep = 0.0F;

    friend bool operator==(const NavBody&, const NavBody&) = default;
};

struct NavTileKey final {
    std::int32_t x = 0;
    std::int32_t z = 0;

    friend auto operator<=>(const NavTileKey&, const NavTileKey&) = default;
};

struct NavTileEntry final {
    NavTileKey at{};
    // Where the reader finds the tile's text, relative to the index's directory; opaque here.
    std::string file;
    // SHA-256 of the tile's text, 64 lowercase hexadecimal digits.
    std::string sha256;
    // How the tool made this tile, in the tool's own word; opaque here. A tool that has a second way to cut a surface
    // says with it which tiles are not of its best.
    std::string method;

    friend bool operator==(const NavTileEntry&, const NavTileEntry&) = default;
};

// A validated index.
struct NavMeshDocument final {
    // What was baked: the SHA-256 of the map's text and of the settings' text. Opaque here; whoever has the map
    // compares.
    std::string mapSha256;
    std::string settingsSha256;
    std::string buildVersion;
    NavBody body;
    // The world length of one unit.
    float horizontalUnit = 0.0F;
    float verticalUnit = 0.0F;
    // This version has exactly one.
    std::vector<NavTileEntry> tiles;

    friend bool operator==(const NavMeshDocument&, const NavMeshDocument&) = default;
};

// A convex polygon: indices into the tile's vertices, its signed area in (x, z) positive (counter-clockwise on a sheet
// with x to the right and z up). Two polygons are neighbours where one's edge (a, b) is the other's (b, a).
using NavPolygon = std::vector<std::uint32_t>;

struct NavTileDocument final {
    NavTileKey at{};
    std::vector<Math::Vec3i> vertices;
    // What paths are found over. A vertex's height is near the floor's, not on it.
    std::vector<NavPolygon> polygons;
    // What a body stands on: polygons of the same kind, whose vertices are at the floor's height.
    std::vector<NavPolygon> floors;
    // For each polygon the floors that lie under it, together all of it, by index in floors from the lowest. A floor can be
    // under several polygons. That they cover the polygon is the tool's to see to.
    std::vector<std::vector<std::uint32_t>> polygonFloors;
    // Of the text it was read from, which NavMesh::Build compares with the index.
    std::string textSha256;

    friend bool operator==(const NavTileDocument&, const NavTileDocument&) = default;
};

// Every rule of the index: InvalidNavMesh otherwise. N1 JSON with exactly the fields, N2 schema and version, N3 the two
// hashes and build_version, N4 the body, N5 the units, N6 the tiles, N7 the text's size.
[[nodiscard]] NavigationResult<NavMeshDocument> ParseNavMesh(std::string_view text);

// Every rule of a tile that needs no index: InvalidNavTile otherwise. T1 JSON with exactly the fields, T2 schema and
// version, T3 coordinates within +-2^20, T4 polygons and floors of 3 to 16 different vertices, T5 each convex with a positive
// area, T6 every directed edge in one polygon only (more would give an edge two neighbours), T7 one floor or more under
// every polygon; N7 for its size.
[[nodiscard]] NavigationResult<NavTileDocument> ParseNavTile(std::string_view text);

} // namespace GYO::Engine::Navigation
