#pragma once

// A player's directory of the test's own, removed after it: the save at its path, its bytes read and put as they are.

#include "object_fps_pvp/client/Screens.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <system_error>

namespace object_fps_pvp::test {

struct SaveFolder final {
    std::filesystem::path root;
    SaveFolder() {
        std::random_device random;
        root = std::filesystem::temp_directory_path() / ("gyo_pvp_save_folder_" + std::to_string(random()) + "_" + std::to_string(random()));
        std::filesystem::create_directories(root);
    }
    ~SaveFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    SaveFolder(const SaveFolder&) = delete;
    SaveFolder& operator=(const SaveFolder&) = delete;
    [[nodiscard]] std::string Path() const { return object_fps_pvp::client::SavePath(root.string()); }
    [[nodiscard]] std::string Bytes() const {
        std::ifstream in(Path(), std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }
    void Put(const std::string& bytes) const {
        std::ofstream out(Path(), std::ios::binary);
        out << bytes;
    }
};

} // namespace object_fps_pvp::test
