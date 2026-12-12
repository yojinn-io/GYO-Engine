#pragma once

#include "doctest/doctest.h"

#include "model_viewer/ModelEvents.hpp"

#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace model_viewer_tests {

inline const std::filesystem::path kFixtures = std::filesystem::path(GYO_MODEL_VIEWER_FIXTURES);
// A triangle skinned to one node, with the clip "Take" of 2/30 s (tests/model_viewer/fixtures/README.md).
inline const std::filesystem::path kTriangle = kFixtures / "animated_triangle.fbx";

inline std::string ReadText(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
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
    const auto path = std::filesystem::path(GYO_MODEL_VIEWER_WORK) / name;
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

inline std::uint64_t Bits(const double value) { return std::bit_cast<std::uint64_t>(value); }

} // namespace model_viewer_tests
