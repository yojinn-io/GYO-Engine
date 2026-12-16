#pragma once

#include "item_editor/ItemDatabase.hpp"

#include "engine/kernel/World.hpp"

namespace item_editor::gui {

// The database behind the document World's window, for a test to change it as the window's operations would; null
// before the window's state is in the World.
[[nodiscard]] ItemDatabase* DatabaseOf(GYO::Kernel::World& world);

} // namespace item_editor::gui
