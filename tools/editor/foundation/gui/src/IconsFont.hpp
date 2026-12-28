#pragma once

#include <string_view>

namespace editor::detail {

// foundation/icons/bootstrap-icons.ttf as the program carries it (generated at configure time).
[[nodiscard]] std::string_view IconsFont() noexcept;

} // namespace editor::detail
