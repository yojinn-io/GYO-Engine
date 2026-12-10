#pragma once

#include "doctest/doctest.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace audio_editor_tests {

inline const std::filesystem::path kReference = std::filesystem::path(GYO_AUDIO_EDITOR_FIXTURES) / "reference";

inline std::vector<std::byte> ReadBytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    const std::vector<char> chars((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<std::byte> bytes(chars.size());
    for (std::size_t index = 0; index < chars.size(); ++index) bytes[index] = static_cast<std::byte>(chars[index]);
    return bytes;
}

inline std::string ReadText(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

inline void WriteText(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
    REQUIRE(out.good());
}

inline std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

// A fresh empty folder under the build tree.
inline std::filesystem::path WorkDirectory(const std::string& name) {
    const auto path = std::filesystem::path(GYO_AUDIO_EDITOR_WORK) / name;
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

// A content root: content.json listing the catalogs in order, each written as given.
inline void WriteContent(const std::filesystem::path& root,
                         const std::vector<std::pair<std::string, std::string>>& catalogs) {
    std::string list;
    for (const auto& [name, text] : catalogs) {
        list += (list.empty() ? "\"" : ", \"") + name + "\"";
        WriteText(root / name, text);
    }
    WriteText(root / "content.json", "{\n  \"version\": 1,\n  \"catalogs\": [" + list + "]\n}\n");
}

} // namespace audio_editor_tests
