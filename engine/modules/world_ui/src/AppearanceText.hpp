#pragma once

#include <string_view>

namespace GYO::Engine::WorldUi::Detail {

// data/ui_appearance.defaults.json as the program carries it (generated at configure time).
[[nodiscard]] std::string_view EngineAppearanceText() noexcept;

} // namespace GYO::Engine::WorldUi::Detail
