#pragma once

#include "item_editor/Error.hpp"

#include <string>
#include <string_view>

// The editor's file access through engine/io (the tool has no file system code of its own). Paths are UTF-8.
namespace item_editor::detail {

// A content file's text. ReadFailed when it cannot be opened or read.
[[nodiscard]] Result<std::string> ReadText(const std::string& path);

// engine/io writes beside the target, then renames over it: a reader sees the old file or the new one. WriteFailed
// when it cannot.
[[nodiscard]] Result<void> WriteTextReplacing(const std::string& path, std::string_view text);

// Removes a file. WriteFailed when it cannot (a missing file included).
[[nodiscard]] Result<void> RemoveFile(const std::string& path);

// Whether something is at the path. ReadFailed when that cannot be told.
[[nodiscard]] Result<bool> Exists(const std::string& path);

} // namespace item_editor::detail
