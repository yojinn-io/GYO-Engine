#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Values.hpp"

#include "engine/asset/Catalog.hpp"

#include <optional>
#include <string>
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

    [[nodiscard]] friend bool operator==(const MapEntry&, const MapEntry&) = default;
};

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
    std::optional<PlayerSize> player;
    // What could not be read of the above; the rest is there.
    Problems problems;

    // The native path of a content path.
    [[nodiscard]] std::string PathOf(const std::string& contentPath) const;
};

// <folder>/editor/description.json: a folder that has it is a game the editor opens.
[[nodiscard]] std::string DescriptionPath(const std::string& folder);

// NotAProject for a folder without a description; InvalidFormat for a description the editor does not read; an error of
// the maps' index, since there is nothing to show without it. A map or a list that cannot be read is a problem.
[[nodiscard]] Result<Project> OpenProject(const std::string& folder);
// The files that say what a project is: its description, the maps, what the lists are read from. Native paths. A file an
// index names is not among them, since the index changes when there is one more.
[[nodiscard]] std::vector<std::string> SourcesOf(const Project& project);
// The game a folder without a description is in: the nearest folder above it that has one. None when it does not open.
[[nodiscard]] std::optional<Project> ProjectAbove(const std::string& folder);

} // namespace editor
