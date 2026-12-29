#pragma once

#include "doctest/doctest.h"

#include "engine/base/Error.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace editor_tests {

inline const std::filesystem::path kContract = GYO_EDITOR_CONTRACT;

// The entries of an asset catalog for every file of the contract's example of data.
inline std::string AssetsOfExample() {
    const std::filesystem::path content = kContract / "data/content";
    std::string assets;
    for (const auto& one : std::filesystem::recursive_directory_iterator(content)) {
        if (!one.is_regular_file()) continue;
        const std::string path = one.path().lexically_relative(content).generic_string();
        std::string id = path.substr(0, path.size() - 5);
        std::ranges::replace(id, '/', '.');
        assets += (assets.empty() ? "" : ", ") + (R"({"id": "example.)" + id + R"(", "type": "text", "path": ")" + path + "\"}");
    }
    return assets;
}

inline std::string ReadFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

inline void WriteFile(const std::filesystem::path& path, const std::string_view text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
    REQUIRE(out.good());
}

inline std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

// What the game's stand-in was asked about, in the order the editor asked (InspectProbe.cpp); given is where its answer is.
inline std::vector<std::filesystem::path> AskedAbout(const std::filesystem::path& given) {
    std::vector<std::filesystem::path> asked;
    std::error_code none;
    for (const auto& one : std::filesystem::directory_iterator(given / "asked_about", none)) asked.push_back(one.path());
    std::ranges::sort(asked);
    return asked;
}

// A fresh, empty folder under the build tree.
inline std::filesystem::path WorkFolder(const std::string& name) {
    const auto path = std::filesystem::path(GYO_EDITOR_WORK) / name;
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

// The value of a Result that must have one; its error is the message when it does not.
template <class R>
auto Need(R result) {
    if (!result) FAIL(GYO::Engine::Base::Describe(result.error()));
    return std::move(*result);
}

inline std::filesystem::path ContentFolder(const std::filesystem::path& root) { return root / "assets/object_fps_pvp"; }

// A project of two maps (one without a scene) with the contract's description: every list and the player's size.
inline std::filesystem::path MakeProject(const std::string& name) {
    const auto root = WorkFolder(name);
    const auto content = ContentFolder(root);
    WriteFile(root / "games/object_fps_pvp/editor/description.json", ReadFile(kContract / "description.json"));
    WriteFile(content / "maps/arenas.json", R"({"version": 1, "arenas": ["town.json", "bare.json"]})");
    WriteFile(content / "maps/town.json", R"({"id": "town", "map": "sample.map.town", "scene": "scenes/town.json"})");
    WriteFile(content / "maps/bare.json", R"({"id": "bare", "map": "sample.map.bare"})");
    WriteFile(content / "scenes/town.json", "{\"version\": 1, \"objects\": []}\n");
    WriteFile(content / "characters/player/character.json", R"({"body": {"height": 1.8, "radius": 0.35}})");
    WriteFile(content / "loot/loot.json", R"({"tables": ["crate.json", "sub/rare.json"]})");
    WriteFile(content / "loot/crate.json", R"({"id": "crate"})");
    WriteFile(content / "loot/sub/rare.json", R"({"id": "rare"})");
    WriteFile(content / "merchants/merchants.json", R"({"merchants": ["a.json"]})");
    WriteFile(content / "merchants/a.json", R"({"id": "outfitter"})");
    WriteFile(content / "content.json", R"({"version": 1, "catalogs": ["asset_catalog.json"]})");
    WriteFile(content / "asset_catalog.json", R"({"version": 1, "assets": [
        {"id": "sample.leave", "type": "timeline", "path": "leave.json"}, {"id": "sample.note", "type": "text", "path": "note.txt"}]})");
    return root;
}

inline std::string ProjectFolder(const std::filesystem::path& root) {
    return Utf8(root / "games/object_fps_pvp");
}

} // namespace editor_tests
