#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Values.hpp"
#include "editor/foundation/Watch.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/json/Document.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

// A game opened by its folder: its description, its maps and the ids its lists have. It is read from the content files
// themselves, so it opens without a build of the game.
namespace editor {

struct MapEntry final {
    std::string id;
    std::string file;                 // the arena's own file, a content path
    std::string map;                  // the voxel map's id in the catalog
    std::optional<std::string> scene; // what is placed in it, a content path
    std::optional<double> floor;      // the ground's height; none: the ground is the map's own
    std::optional<double> width;      // along x from 0, in metres
    std::optional<double> depth;      // along z
    std::vector<Placement> spawns{};  // where players start; none when one of them is not written so, which the game says
    std::optional<double> killHeight{}; // who is below it is dead

    [[nodiscard]] friend bool operator==(const MapEntry&, const MapEntry&) = default;
    // But for its size, its kill height and where players start, which one that is open takes as they come to be.
    [[nodiscard]] bool IsSamePlace(const MapEntry& other) const {
        return std::tie(id, file, map, scene, floor) == std::tie(other.id, other.file, other.map, other.scene, other.floor);
    }
};

// The member with the places players start at, and those of each.
inline constexpr std::string_view kSpawns = "spawns";
inline constexpr std::string_view kSpawnAt = "position";
inline constexpr std::string_view kSpawnYaw = "yaw";
// What an arena's file says. file: its content path.
[[nodiscard]] Result<MapEntry> MapIn(const GYO::Engine::Json::ObjectView& arena, const std::string& file);

struct PlayerSize final {
    double height = 0;
    double radius = 0;
};

struct Project final {
    std::string folder;  // absolute
    std::string content; // the content root, absolute
    Description description;
    std::vector<MapEntry> maps;
    // Which content each id is; none when it cannot be read.
    std::optional<GYO::Engine::Asset::Content> catalogs;
    ListIds lists;
    RecordAt recordAt{}; // of the data that is open; none: what goes through a record is not known
    std::optional<PlayerSize> player;
    // What could not be read of the above; the rest is there.
    Problems problems;

    // The native path of a content path.
    [[nodiscard]] std::string PathOf(const std::string& contentPath) const;
    // The content path of what the catalogs have by that id.
    [[nodiscard]] std::optional<std::string> PathOfId(std::string_view id) const;
};

// <folder>/editor/description.json: a folder that has it is a game the editor opens.
[[nodiscard]] std::string DescriptionPath(const std::string& folder);

// NotAProject for a folder without a description; InvalidFormat for a description the editor does not read; an error of
// the maps' index, since there is nothing to show without it. A map or a list that cannot be read is a problem.
// sources: every file it is made of, also when it does not open, as each was before it was read. One that could not be
// read is among them, since it may be right the next time.
[[nodiscard]] Result<Project> OpenProject(const std::string& folder, std::vector<SeenFile>* sources = nullptr);
// The game a folder without a description is in: the nearest folder above it that has one. None when it does not open.
[[nodiscard]] std::optional<Project> ProjectAbove(const std::string& folder);

} // namespace editor
