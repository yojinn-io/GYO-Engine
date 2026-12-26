#pragma once

#include "editor/foundation/Error.hpp"

#include <optional>
#include <string>

// The editor's file access, through engine/io. Paths are native, UTF-8, '/' separated.
namespace editor {

[[nodiscard]] Result<std::string> ReadText(const std::string& path);
// None when there is no file.
[[nodiscard]] Result<std::optional<std::string>> ReadTextIfPresent(const std::string& path);

} // namespace editor
