#pragma once

#include <string_view>

namespace editor::detail {

// foundation/icons/icons.json as the program carries it (generated at configure time).
[[nodiscard]] std::string_view IconsText() noexcept;

} // namespace editor::detail
