#pragma once

#include "engine/orchestration/Product.hpp"

#include <string>

namespace audio_editor {

// The editor's Product (plugins/imgui's README): the document World (world_imgui, the editor's window System, the 2D
// camera Dear ImGui is drawn over) and the render World that extracts it (imgui_render). windowed adds the backends:
// sdl_window to the document World and sdl_gpu to the render World; without them the Product runs headless (the GUI
// test). The preview plays through the Product's mixer when one is there (sdl_audio, carried by the Product). file is
// a project (.json) or a source WAV to open, or empty; UTF-8.
[[nodiscard]] GYO::Engine::Orchestration::ProductDescription DescribeEditor(const std::string& file, bool windowed);

// Opens the window and runs until it closes. The process exit code: 0 closed, 1 the Product did not start or a frame
// failed.
[[nodiscard]] int RunEditorWindow(const std::string& file);

} // namespace audio_editor
