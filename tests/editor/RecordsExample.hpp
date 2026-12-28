#pragma once

#include "editor/data/Records.hpp"

#include "TestSupport.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace editor_tests {

namespace fs = std::filesystem;

// The example as a project of its own, with a map that has a chest and two things to pick up.
struct Example final {
    explicit Example(const std::string& name) : root(WorkFolder(name)) {
        fs::copy(kContract / "data/content", root / "content", fs::copy_options::recursive);
        WriteFile(root / "editor/description.json", ReadFile(kContract / "data/description.json"));
        Write("maps/arenas.json", R"({"version": 1, "arenas": ["town.json"]})");
        Write("maps/town.json", R"({"id": "town", "map": "example.map.town", "scene": "scenes/town.json"})");
        Write("scenes/town.json", R"({"version": 1, "objects": [
            {"id": 801, "set": "chests", "data": {"at": [1, 0, 1], "yaw": 0, "table": "crate"}},
            {"id": 201, "set": "pickups", "data": {"at": [2, 0, 1], "yaw": 0, "content": {"item": "nails", "count": 5}}},
            {"id": 202, "set": "pickups", "data": {"at": [3, 0, 1], "yaw": 0, "content": {"table": "kit"}}}]})");
        Write("characters/player/character.json", R"({"body": {"height": 1.8, "radius": 0.35}})");
        Write("content.json", R"({"version": 1, "catalogs": ["asset_catalog.json"]})");
        Write("asset_catalog.json", R"({"version": 1, "assets": []})");
    }

    void Write(const std::string& path, const std::string& text) const { WriteFile(root / "content" / path, text); }
    void Change(const std::string& path, const std::string& written, const std::string& instead) const {
        std::string text = ReadFile(root / "content" / path);
        const std::size_t at = text.find(written);
        REQUIRE(at != std::string::npos);
        Write(path, text.replace(at, written.size(), instead));
    }
    editor::data::Records Read() const {
        return editor::data::Records::Read(std::make_shared<const editor::Project>(Need(editor::OpenProject(Utf8(root)))));
    }

    fs::path root;
};

} // namespace editor_tests
