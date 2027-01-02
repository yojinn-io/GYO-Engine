#pragma once

#include "AssetsExample.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// The bytes of a file of Goxel's, made here.
namespace editor_tests {

// Of the game's axes, y up, in cells: from the one up to but without the other.
struct GoxBox final {
    std::array<int, 3> from;
    std::array<int, 3> to;
    std::uint32_t color = 0x808080;
};

struct GoxLayer final {
    std::string name;
    std::vector<GoxBox> boxes;
    bool isShown = true;
    bool isCopy = false;
};

inline std::string Gox(const std::vector<GoxLayer>& layers) {
    const auto chunk = [](const std::string& type, const std::string& data) {
        std::string text = type;
        Put(text, static_cast<std::uint32_t>(data.size()), 4);
        return text + data + std::string(4, '\0');
    };
    const auto entry = [](std::string& text, const std::string& key, const std::string& value) {
        Put(text, static_cast<std::uint32_t>(key.size()), 4);
        text += key;
        Put(text, static_cast<std::uint32_t>(value.size()), 4);
        text += value;
    };
    std::string blocks;
    std::string dictionaries;
    std::uint32_t next = 0;
    for (const GoxLayer& layer : layers) {
        // 16 a side as a picture of 64: a row's filter before each 64 pixels.
        std::map<std::array<int, 3>, std::string> parts;
        for (const GoxBox& box : layer.boxes) {
            for (int x = box.from[0]; x < box.to[0]; ++x) {
                for (int y = box.from[1]; y < box.to[1]; ++y) {
                    for (int z = box.from[2]; z < box.to[2]; ++z) {
                        const auto low = [](const int cell) { return (cell >= 0 ? cell / 16 : -((15 - cell) / 16)) * 16; };
                        const std::array<int, 3> at{low(x), low(z), low(y)}; // Goxel's z is up
                        std::string& rows = parts.try_emplace(at, 64 * 257, '\0').first->second;
                        const int pixel = x - at[0] + 16 * (z - at[1]) + 256 * (y - at[2]);
                        std::string color;
                        PutBig(color, box.color << 8U | 0xFFU);
                        rows.replace(static_cast<std::size_t>(pixel / 64 * 257 + 1 + pixel % 64 * 4), 4, color);
                    }
                }
            }
        }
        std::string dictionary;
        Put(dictionary, static_cast<std::uint32_t>(parts.size()), 4);
        for (const auto& [at, rows] : parts) {
            blocks += chunk("BL16", PngOf(64, 64, 6, rows));
            Put(dictionary, next++, 4);
            for (const int one : at) Put(dictionary, static_cast<std::uint32_t>(one), 4);
            Put(dictionary, 0, 4);
        }
        entry(dictionary, "name", layer.name);
        entry(dictionary, "visible", std::string(1, layer.isShown ? '\1' : '\0'));
        if (layer.isCopy) entry(dictionary, "base_id", std::string("\7\0\0\0", 4));
        Put(dictionary, 0, 4);
        dictionaries += chunk("LAYR", dictionary);
    }
    std::string text = "GOX ";
    Put(text, 2, 4);
    return text + blocks + dictionaries;
}

} // namespace editor_tests
