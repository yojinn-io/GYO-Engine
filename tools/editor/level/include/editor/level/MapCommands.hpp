#pragma once

#include "editor/level/MapChange.hpp"

#include "engine/shell/OperationTable.hpp"

#include <iosfwd>
#include <memory>
#include <span>
#include <string>
#include <string_view>

// What can be done to the maps a game has, by name, without one that is open. Each is done at once, and no step leads back.
namespace editor::level {

namespace op {
inline constexpr std::string_view kNewMap = "level.new_map";
inline constexpr std::string_view kRemoveMap = "level.remove_map";
inline constexpr std::string_view kTerrainLayers = "level.terrain_layers";
inline constexpr std::string_view kImportTerrain = "level.import_terrain";
} // namespace op

struct Maps final {
    std::shared_ptr<const Project> project;
    Workspace workspace;
    PendingSave::Ask ask;
    // Of the last that could not be done.
    MapPlan refused{};
};

using MapOperationTable = GYO::Engine::Shell::OperationTable<Maps, Error>;
[[nodiscard]] const MapOperationTable& MapOperations();
[[nodiscard]] std::string MapCommandsHelp();
// <operation> <game folder> [its words]. The exit status is RunCommand's.
[[nodiscard]] int RunMapCommand(std::span<const std::string> words, const std::string& userFolder, std::ostream& out, std::ostream& err);

} // namespace editor::level
