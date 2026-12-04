#pragma once

// Reading a content file's text, for the World library's loaders (rules, expeditions, the game's content).

#include "engine/io/fs/NativeFileSystem.hpp"

#include <optional>
#include <string>

namespace object_fps_pvp::world {

// The file's UTF-8 text; nullopt with error naming the path and why it does not read.
[[nodiscard]] std::optional<std::string> ReadContentText(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& path, std::string& error);

} // namespace object_fps_pvp::world
