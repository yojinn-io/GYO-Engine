#include "world/ContentText.hpp"

#include "data/JsonFields.hpp"

#include "engine/io/helpers/ReadAllText.hpp"

#include <exception>
#include <vector>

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

bool ReadListed(const ListedFolder& list, const std::function<bool(const std::string& file, std::string_view text, std::string& error)>& take, std::string& error) {
    GYO::Engine::IO::FS::NativeFileSystem fs;
    const std::string listPath = list.folder + std::string{list.file};
    const auto listText = ReadContentText(fs, listPath, error);
    if (!listText) return false;
    std::vector<std::string> files;
    try {
        files = data::ParseFileList(*listText, list.member, list.noun, list.entry);
    } catch (const std::exception& exception) {
        error = listPath + ": " + exception.what();
        return false;
    }
    for (const std::string& file : files) {
        const auto text = ReadContentText(fs, list.folder + file, error);
        if (!text) return false;
        if (!take(file, *text, error)) {
            error = list.folder + file + ": " + error;
            return false;
        }
    }
    return true;
}

} // namespace object_fps_pvp::world
