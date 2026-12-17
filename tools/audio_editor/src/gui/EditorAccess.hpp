#pragma once

#include "audio_editor/Editor.hpp"
#include "engine/kernel/World.hpp"

#include <string>

namespace audio_editor::gui {

// The editor behind the document World's window, for a test to change it as the window's operations would; null
// before the window's state is in the World.
[[nodiscard]] Editor* EditorOf(GYO::Kernel::World& world);

// Open the WAV or project at path, as the window's File menu asks for it, on the next frame: at once when nothing is
// unsaved, else after the answer to imgui_tool_window's unsaved prompt.
void RequestOpen(GYO::Kernel::World& world, std::string path);

} // namespace audio_editor::gui
