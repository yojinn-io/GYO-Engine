#pragma once

// Reading a content file's text, for the World library's loaders (rules, expeditions, the game's content).

#include "engine/io/fs/NativeFileSystem.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::world {

// The file's UTF-8 text; nullopt with error naming the path and why it does not read.
[[nodiscard]] std::optional<std::string> ReadContentText(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& path, std::string& error);

// A folder's list of content files (data::ParseFileList's: member, noun and entry are its words).
struct ListedFolder final {
    // With its slash, and the list's own file in it.
    std::string folder;
    std::string_view file;
    std::string_view member;
    std::string_view noun;
    std::string_view entry;
};
// Reads the list and gives take each file it names (its name there, its text), in its order. False with error naming the
// file, at the first that does not read or that take refuses (false, with what was wrong in its error).
[[nodiscard]] bool ReadListed(const ListedFolder& list, const std::function<bool(const std::string& file, std::string_view text, std::string& error)>& take, std::string& error);

} // namespace object_fps_pvp::world
