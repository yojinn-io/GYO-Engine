#pragma once

#include "doctest/doctest.h"

#include "voxel_map_editor/ChunkedMap.hpp"
#include "voxel_map_editor/Grid.hpp"

#include <array>
#include <cstdint>
#include <filesystem>

#include <fstream>
#include <sstream>
#include <string>

// Helpers shared by the voxel map editor's tests.
namespace voxel_map_editor::test {

inline std::string ReadText(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    REQUIRE_MESSAGE(file, path);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

inline std::string ReadFixture(const std::string& name) { return ReadText(std::string(GYO_VOXEL_MAP_FIXTURES) + "/" + name); }

// The grid most cases start from: the default shapes and three blocks, a cube, a slab and a stair.
inline GridDocument TestGrid() {
    GridDocument grid;
    grid.shapes = DefaultShapes();
    grid.blocks = {{"stone", 0, {100, 100, 100, 255}}, {"half", 1, {10, 20, 30, 255}}, {"stairs", 2, {1, 2, 3, 255}}};
    return grid;
}

// A fixed linear congruential generator: the same sets on every platform.
struct Random final {
    std::uint64_t state;
    std::int32_t Next(const std::uint32_t bound) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<std::int32_t>((state >> 33) % bound);
    }
    Cell AnyCell() {
        const auto block = static_cast<std::uint16_t>(1 + Next(3));
        return {block, static_cast<std::uint8_t>(Next(24))};
    }
    // A cell near chunk borders (around -16, 0 and 16 on x and z, 0 to 17 on y).
    Vec3i NearBorders() {
        const auto around = [this](const std::int32_t centre) { return centre - 3 + Next(6); };
        const std::array<std::int32_t, 3> centres{-16, 0, 16};
        return {around(centres[static_cast<std::size_t>(Next(3))]), Next(18),
                around(centres[static_cast<std::size_t>(Next(3))])};
    }
};

// Three random shapes of 1 to 3 boxes anywhere in the cell (off the 8-unit lattice, overlapping), one block each.
inline void RandomShapes(GridDocument& grid, Random& random) {
    grid.shapes.clear();
    for (int s = 0; s < 3; ++s) {
        Shape shape{"s" + std::to_string(s), {}};
        const int boxes = 1 + random.Next(3);
        for (int b = 0; b < boxes; ++b) {
            Box box;
            for (std::size_t axis = 0; axis < 3; ++axis) {
                box.minimum[axis] = random.Next(16);
                box.maximum[axis] =
                    box.minimum[axis] + 1 + random.Next(static_cast<std::uint32_t>(16 - box.minimum[axis]));
            }
            shape.boxes.push_back(box);
        }
        grid.shapes.push_back(shape);
    }
    for (std::size_t b = 0; b < grid.blocks.size(); ++b) grid.blocks[b].shape = static_cast<std::uint32_t>(b);
}

inline GridDocument RandomGrid(Random& random, const bool randomShapes = false) {
    auto grid = TestGrid();
    if (randomShapes) RandomShapes(grid, random);
    const int count = 20 + random.Next(80);
    for (int i = 0; i < count; ++i) grid.Set(random.NearBorders(), random.AnyCell());
    grid.Set({40, 0, 40}, {1, 0}); // never edited, so a grid never becomes empty
    return grid;
}

inline MapText Texts(const BakedMap& map) {
    const std::string source = "test";
    auto text = WriteMap(map, AsBytes(source));
    REQUIRE_MESSAGE(text, (text ? std::string() : text.error().message + " " + text.error().detail));
    return std::move(text).value();
}

inline bool SameTexts(const MapText& a, const MapText& b) {
    if (a.index != b.index || a.regions.size() != b.regions.size()) return false;
    for (std::size_t i = 0; i < a.regions.size(); ++i)
        if (a.regions[i].file != b.regions[i].file || a.regions[i].text != b.regions[i].text) return false;
    return true;
}

inline std::filesystem::path Work(const std::string& name) {
    const auto path = std::filesystem::path(GYO_VOXEL_MAP_WORK) / name;
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

} // namespace voxel_map_editor::test
