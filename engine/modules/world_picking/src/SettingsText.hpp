#pragma once

#include <string_view>

namespace GYO::Engine::WorldPicking::Detail {

// data/picking.settings.json as the program carries it (generated at configure time).
[[nodiscard]] std::string_view EngineSettingsText() noexcept;

} // namespace GYO::Engine::WorldPicking::Detail
