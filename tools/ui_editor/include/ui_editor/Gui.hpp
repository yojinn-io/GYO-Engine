#pragma once

#include "engine/orchestration/Product.hpp"

#include <string>

namespace ui_editor {

// The editor's Product (imgui_tool_window's DescribeToolProduct): the document World with world_imgui, world_picking,
// world_ui and the editor's Systems, and a preview camera on a render target the canvas panel shows, where world_ui
// lays out and composes a copy of the document being edited (its fonts added to UiText from their files, its images
// added to the AssetStore from theirs); the render World with imgui_render and ui_render. windowed adds sdl_window and
// sdl_gpu; without them the Product runs headless (the GUI test). file: a document (.ui_source.json) or a game's gyo.ui
// to open, or empty; UTF-8.
[[nodiscard]] GYO::Engine::Orchestration::ProductDescription DescribeEditor(const std::string& file, bool windowed);

// Opens the window and runs until it closes. The process exit code: 0 closed, 1 the Product did not start or a frame
// failed.
[[nodiscard]] int RunEditorWindow(const std::string& file);

} // namespace ui_editor
