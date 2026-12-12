#pragma once

#include "model_viewer/Viewer.hpp"

#include "engine/kernel/World.hpp"

namespace model_viewer::gui {

// The viewer behind the document World's window, for a test to change it as the window's operations would; null
// before the window's state is in the World.
[[nodiscard]] Viewer* ViewerOf(GYO::Kernel::World& world);

} // namespace model_viewer::gui
