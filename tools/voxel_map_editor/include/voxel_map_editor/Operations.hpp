#pragma once

#include "voxel_map_editor/Document.hpp"
#include "voxel_map_editor/Grid.hpp"

#include "engine/shell/OperationTable.hpp"

#include <string_view>

// The voxel map editor's operations: each registered once in the table, called by the command line, the window's
// keys and menu, and tests (engine/modules/shell). A drag of the brush, the shape or the laser is the window's own,
// frame by frame (one undo step when it is released); choosing a tool, a mode, the orientation or the view is the
// window's state, not an operation.
namespace voxel_map_editor {

using OperationTable = GYO::Engine::Shell::OperationTable<VoxelDocument, Error>;

// On the open document: voxel.open, voxel.inspect, voxel.set_cells, voxel.fill_shape, voxel.brush_stroke, voxel.undo,
// voxel.redo, voxel.save and voxel.import_gox. On files only (the command line's commands): voxel.build_map,
// voxel.verify_map, voxel.inspect_grid, voxel.inspect_map, voxel.catalog, voxel.import_boxes, voxel.import_gox_file
// and voxel.synthesize. Reply::text is what the command line prints or the window's status; Reply::data is a JSON
// object. InvalidOption for a value the parameters' shapes take that the operation does not accept; NotOpen for an
// operation on the open document while none is open.
void AddOperations(OperationTable& table);

// The table with every operation.
[[nodiscard]] OperationTable MakeOperationTable();

// The command line's command for an operation (build-map ↔ voxel.build_map, inspect ↔ voxel.inspect_grid, ...);
// empty when the command is none of them.
[[nodiscard]] std::string_view OperationForCommand(std::string_view command);

} // namespace voxel_map_editor
