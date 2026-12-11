#pragma once

#include "engine/orchestration/Product.hpp"

#include <string>

namespace voxel_map_editor {

// The grid the window edits and the map folder each save writes (UTF-8). Both empty: nothing open yet (File > Open or
// New). A grid that does not exist is a new one.
struct EditorPaths final {
    std::string grid;
    std::string mapDirectory;
};

// The editor's Product (imgui_tool_window's DescribeToolProduct): the document World with world_imgui, the editor's Systems,
// the preview camera drawing the map's chunks (Mesh3d) into a render target the panel shows; the render World with
// imgui_render and mesh_render. windowed adds sdl_window and sdl_gpu; without them the Product runs headless (the GUI
// test).
[[nodiscard]] GYO::Engine::Orchestration::ProductDescription DescribeEditor(const EditorPaths& paths, bool windowed);

// Opens the window and runs until it closes. The process exit code: 0 closed, 1 the Product did not start or a frame
// failed.
[[nodiscard]] int RunEditorWindow(const EditorPaths& paths);

} // namespace voxel_map_editor
