#pragma once

#include "item_editor/ItemDatabase.hpp"

#include "engine/kernel/World.hpp"

#include <optional>
#include <string>

namespace item_editor::gui {

// The database behind the document World's window, for a test to change it as the window's operations would; null
// before the window's state is in the World.
[[nodiscard]] ItemDatabase* DatabaseOf(GYO::Kernel::World& world);

// New database (no path) or open the document at path, as the window's File menu asks for it, on the next frame: at
// once when nothing is unsaved, else after the answer to imgui_tool_window's unsaved prompt.
void RequestReplace(GYO::Kernel::World& world, std::optional<std::string> path);

} // namespace item_editor::gui
