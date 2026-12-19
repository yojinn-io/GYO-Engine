#include "world/ContentText.hpp"

#include "engine/io/helpers/ReadAllText.hpp"

namespace object_fps_pvp::world {

std::optional<std::string> ReadContentText(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& path, std::string& error) {
    auto uri = GYO::Engine::IO::FS::NativeFileUri(path);
    if (!uri) {
        error = path + ": " + GYO::Engine::Base::Describe(uri.error());
        return std::nullopt;
    }
    auto text = GYO::Engine::IO::Helpers::ReadAllTextUtf8(fs, *uri);
    if (!text) {
        error = path + ": " + GYO::Engine::Base::Describe(text.error());
        return std::nullopt;
    }
    return std::move(*text);
}

} // namespace object_fps_pvp::world
