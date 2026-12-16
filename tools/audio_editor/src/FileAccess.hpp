#pragma once

#include "audio_editor/Error.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The editor's file access through engine/io (the tool has no file system code of its own). Paths are UTF-8.
namespace audio_editor::detail {

// Larger sources and project files are refused rather than read whole: about four minutes of 48 kHz 24-bit stereo.
inline constexpr std::size_t kMaxReadBytes = std::size_t{64} * 1024U * 1024U;

// ReadFailed when the file cannot be opened or read, or is larger than kMaxReadBytes.
[[nodiscard]] Result<std::vector<std::byte>> ReadFile(const std::string& path);

// engine/io writes beside the target, then renames over it: a reader sees the old file or the new one. Missing
// folders above the target are created. WriteFailed when it cannot.
[[nodiscard]] Result<void> WriteFileReplacing(const std::string& path, std::span<const std::byte> bytes);

// The extension of a path's last name (after either separator), lowercased (ASCII); empty when the name has no '.'.
[[nodiscard]] std::string Extension(std::string_view path);

// The last name of a path, after either separator.
[[nodiscard]] std::string_view FileName(std::string_view path) noexcept;

// The path with links and '..' resolved (OS::Files::ResolvedPath), to tell whether two paths name one file.
[[nodiscard]] Result<std::string> Resolved(const std::string& path);

} // namespace audio_editor::detail
