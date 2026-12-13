#pragma once

#include "asset_builder/Error.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

// The builder's file access through engine/io (the tool has no file system code of its own). Paths are UTF-8.
namespace asset_builder::detail {

// Larger files are refused rather than read whole (the size the model and sound loaders take by default).
inline constexpr std::size_t kMaxReadBytes = std::size_t{64} * 1024U * 1024U;

// ReadFailed when the file cannot be opened or read, or is larger than kMaxReadBytes.
[[nodiscard]] Result<std::vector<std::byte>> ReadFile(const std::string& path);

// engine/io writes beside the target, then renames over it: a reader sees the old file or the new one. Missing
// folders above the target are created. WriteFailed when it cannot.
[[nodiscard]] Result<void> WriteFileReplacing(const std::string& path, std::span<const std::byte> bytes);

// The path made absolute the platform's way, in '/' form (OS::Files::MakeAbsolute). ReadFailed when it cannot be.
[[nodiscard]] Result<std::string> Absolute(const std::string& path);

// The path with links and '..' resolved (OS::Files::ResolvedPath), to tell whether two paths name one file.
[[nodiscard]] Result<std::string> Resolved(const std::string& path);

// The path with each existing name spelled as its directory stores it (OS::Files::PathAsStored). ReadFailed when the
// OS cannot say.
[[nodiscard]] Result<std::string> PathAsStored(const std::string& path);

// The names in a folder, one level, sorted (OS::Files::ListDirectory). ReadFailed when it cannot be listed, NotFound
// included (the caller asks Exists first when a missing folder means something).
[[nodiscard]] Result<std::vector<std::string>> ListDirectory(const std::string& path);

// Removes a file; one that is not there is left so (OS::Files::RemoveFile). WriteFailed when it cannot.
[[nodiscard]] Result<void> RemoveIfPresent(const std::string& path);

// Whether a file is there (OS::Files::Exists; a missing folder above it is false). ReadFailed when the OS cannot say.
[[nodiscard]] Result<bool> Exists(const std::string& path);

} // namespace asset_builder::detail
