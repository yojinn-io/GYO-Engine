#pragma once

#include <string_view>

namespace editor::detail {

// level/words.json as the program carries it (generated at configure time).
[[nodiscard]] std::string_view LevelWordsText() noexcept;

} // namespace editor::detail
