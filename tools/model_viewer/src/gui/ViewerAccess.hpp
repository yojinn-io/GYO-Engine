#pragma once

#include "model_viewer/Operations.hpp"
#include "model_viewer/Viewer.hpp"

#include "engine/kernel/World.hpp"
#include "engine/window/Window.hpp"

#include <string>

namespace model_viewer::gui {

// The viewer behind the document World's window, for a test to change it as the window's operations would; null
// before the window's state is in the World.
[[nodiscard]] Viewer* ViewerOf(GYO::Kernel::World& world);

// The system dialog the window asks for purpose, starting where the file it replaces is (sound: the sound chosen in
// the window, empty for none).
[[nodiscard]] GYO::Engine::Window::ShowFileDialog DialogFor(DialogPurpose purpose, const Viewer& viewer,
                                                            const std::string& sound);

} // namespace model_viewer::gui
