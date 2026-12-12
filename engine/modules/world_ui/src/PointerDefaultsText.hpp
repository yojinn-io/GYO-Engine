#pragma once

#include <string_view>

namespace GYO::Engine::WorldUi::Detail {

// data/ui_pointer.defaults.json as the program carries it (generated at configure time).
[[nodiscard]] std::string_view EnginePointerDefaultsText() noexcept;

} // namespace GYO::Engine::WorldUi::Detail
