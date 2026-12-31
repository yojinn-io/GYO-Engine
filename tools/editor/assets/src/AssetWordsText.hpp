#pragma once

#include <string_view>

namespace editor::detail {

// data/words.json as the program carries it (generated at configure time).
[[nodiscard]] std::string_view AssetWordsText() noexcept;

} // namespace editor::detail
