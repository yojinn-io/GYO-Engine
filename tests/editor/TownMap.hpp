#pragma once

#include "TestSupport.hpp"

#include "engine/base/Sha256.hpp"

#include <span>

// A small map with things in it.
namespace editor_tests {

inline const std::string kPath = "scenes/town.json";

// As the editor lays a file out, with what it does not know: a member of the file, a kind, a field, a member of an
// object, and numbers written in their own way.
inline const std::string kScene = R"({
  "version": 1,
  "id": "town",
  "note": {
    "by": "hand",
    "n": 1.50
  },
  "objects": [
    {"id": 801, "set": "chests", "data": {"at": [2.0, 1, 3.0], "yaw": 0.0, "size": [1.0, 0.6, 0.6], "color": [0.45, 0.32, 0.18], "slots": 12, "later": 1e2, "table": "crate"}, "on": ["open"]},
    {"id": 990, "set": "portals", "data": {"at": [1.10, 1, 1], "to": null}},
    {"id": 803, "set": "chests", "data": {"at": [2.0, 1.0, 5.0], "yaw": 0.0, "size": [1.0, 0.6, 0.6], "color": [0.45, 0.32, 0.18], "slots": 6, "table": "rare"}},
    {"id": 804, "set": "extracts", "data": {"at": [3.0, 1.0, 9.0], "yaw": 0.0, "size": [1.2, 2.4, 1.2], "color": [0.2, 0.8, 0.9]}}
  ]
}
)";

inline std::string Digest(const std::string& text) {
    return GYO::Engine::Base::Sha256(std::as_bytes(std::span(text)));
}

// maps/town/map.json: one chunk, cells of 1 m: the ground's top at y = 1, a wall from x = 6 to 7.
inline void WriteTownMap(const std::filesystem::path& content) {
    const std::string region = R"({"schema": "gyo.voxel_region", "version": 1, "at": [0, 0], "chunks": [{"at": [0, 0, 0],
        "quads": [[0, 16, 0, 2, 256, 256, 0]],
        "colliders": [{"min": [0, 0, 0], "max": [256, 16, 256]}, {"min": [96, 16, 0], "max": [112, 64, 256]}]}]})";
    const std::string face = "[1, 2, 3, 255]";
    std::string faces = face;
    for (int more = 0; more < 5; ++more) faces += ", " + face;
    WriteFile(content / "maps/town/regions/r_0_0.json", region);
    WriteFile(content / "maps/town/map.json", R"({"schema": "gyo.voxel_map", "version": 1, "source_sha256": ")" + Digest("") +
        R"(", "build_version": "test", "origin": [0, 0, 0], "cell_size": 1.0, "chunk_size": 16, "region_size": 8,
        "bounds": {"min": [0, 0, 0], "max": [0, 0, 0]}, "palette": [{"name": "stone", "faces": [)" + faces + R"(]}],
        "regions": [{"at": [0, 0], "file": "regions/r_0_0.json", "sha256": ")" + Digest(region) + R"("}]})");
}

// The project with that map.
inline std::filesystem::path MakeTown(const std::string& name) {
    const auto root = MakeProject(name);
    const auto content = ContentFolder(root);
    WriteTownMap(content);
    WriteFile(content / "maps/town.json", R"({"id": "town", "map": "sample.map.town", "scene": "scenes/town.json", "width": 16, "depth": 16})");
    WriteFile(content / "asset_catalog.json",
              R"({"version": 1, "assets": [{"id": "sample.map.town", "type": "voxel_map", "path": "maps/town/map.json"}]})");
    WriteFile(content / kPath, kScene);
    // This game's builds, of which there is none: not those of the repository the tests are in.
    std::filesystem::create_directories(root / "build/target/_build");
    return root;
}

} // namespace editor_tests
