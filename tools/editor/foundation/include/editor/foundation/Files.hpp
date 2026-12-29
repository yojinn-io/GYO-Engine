#pragma once

#include "editor/foundation/Error.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The editor's file access, through engine/io. Paths are native, UTF-8, '/' separated.
namespace editor {

// Which bytes a file held: the hash of its content, or none when there was no file.
using FileVersion = std::optional<std::uint64_t>;

// The version of a file holding this text.
[[nodiscard]] FileVersion VersionOf(std::string_view text);
[[nodiscard]] Result<FileVersion> VersionOfFile(const std::string& path);

[[nodiscard]] Result<std::string> ReadText(const std::string& path);
// None when there is no file.
[[nodiscard]] Result<std::optional<std::string>> ReadTextIfPresent(const std::string& path);
// A reader of the path sees the old file or all of the new one. Missing folders above it are created.
[[nodiscard]] Result<void> WriteTextReplacing(const std::string& path, std::string_view text);
// A part of a file's name that no other file of this or another editor has.
[[nodiscard]] std::string UniqueName();
// No file is a success.
[[nodiscard]] Result<void> RemoveIfPresent(const std::string& path);

namespace detail {

// Removes the files of a question when it is over. What stays is only litter in the editor's own folder.
class Litter final {
public:
    explicit Litter(std::vector<std::string> paths) : paths_(std::move(paths)) {}
    Litter(const Litter&) = delete;
    Litter& operator=(const Litter&) = delete;
    ~Litter() {
        for (const std::string& path : paths_) static_cast<void>(RemoveIfPresent(path));
    }

private:
    std::vector<std::string> paths_;
};

} // namespace detail

} // namespace editor
