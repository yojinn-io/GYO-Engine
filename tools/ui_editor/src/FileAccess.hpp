#pragma once

#include "ui_editor/Error.hpp"

#include "engine/io/helpers/UserFiles.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The editor's file access through engine/io (the tool has no file system code of its own). Paths are UTF-8.
namespace ui_editor::detail {

// Larger files are refused rather than read whole (model_viewer's limit; a UI document is far smaller).
inline constexpr std::size_t kMaxReadBytes = std::size_t{64} * 1024U * 1024U;

// ReadFailed when the file cannot be opened or read, or is larger than kMaxReadBytes.
[[nodiscard]] Result<std::vector<std::byte>> ReadFile(const std::string& path);
// Whether the path's name ends in suffix, in any case.
[[nodiscard]] bool EndsWith(std::string_view path, std::string_view suffix) noexcept;
// Whether a file is at path (false also when it cannot be told).
[[nodiscard]] bool FileExists(const std::string& path);

// engine/io writes beside the target, then renames over it: a reader sees the old file or the new one. Missing
// folders above the target are created. WriteFailed when it cannot.
[[nodiscard]] Result<void> WriteFileReplacing(const std::string& path, std::span<const std::byte> bytes);

// What the file is now (exists false when there is none); ReadFailed when it cannot be read.
[[nodiscard]] Result<GYO::Engine::IO::Helpers::FileStamp> StampOf(const std::string& path);

} // namespace ui_editor::detail
