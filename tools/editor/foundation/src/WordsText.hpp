#pragma once

#include <string_view>

namespace editor::detail {

// foundation/words.json as the program carries it (generated at configure time).
[[nodiscard]] std::string_view FoundationWordsText() noexcept;

} // namespace editor::detail
