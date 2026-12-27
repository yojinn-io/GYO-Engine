#pragma once

#include <span>
#include <string>

#include "engine/base/Sha256.hpp"

// The texts of a valid index and tile, field by field, so that a case changes one of them.
namespace navigation_test {

inline std::string Sha(const std::string& text) { return GYO::Engine::Base::Sha256(std::as_bytes(std::span(text))); }

inline const std::string kHexA(64, 'a');
inline const std::string kHexB(64, 'b');

struct TileText final {
    std::string schema = "\"gyo.nav_tile\"";
    std::string version = "3";
    std::string at = "[0, -1]";
    // Two unit squares side by side, the second a step higher at its far side; under it the floor is that high all over.
    std::string vertices = "[[0,0,0], [1,0,0], [2,1,0], [2,1,1], [1,0,1], [0,0,1], [1,1,0], [1,1,1]]";
    std::string polygons = "[[0,1,4,5], [1,2,3,4]]";
    std::string floors = "[[0,1,4,5], [6,2,3,7]]";
    std::string polygonFloors = "[[0], [1]]";
    std::string seams = "[]";
    std::string extra;

    [[nodiscard]] std::string Text() const {
        return "{\"schema\": " + schema + ", \"version\": " + version + ", \"at\": " + at + ", \"vertices\": " + vertices +
               ", \"polygons\": " + polygons + ", \"floors\": " + floors + ", \"polygon_floors\": " + polygonFloors +
               ", \"seams\": " + seams + extra + "}";
    }
};

struct IndexText final {
    std::string schema = "\"gyo.nav_mesh\"";
    std::string version = "3";
    std::string map = "\"" + kHexA + "\"";
    std::string settings = "\"" + kHexB + "\"";
    std::string build = "\"some tool 1\"";
    std::string body = R"({"name": "human", "radius": 0.25, "height": 1.8, "max_step": 0.5})";
    std::string unit = R"({"horizontal": 0.5, "vertical": 0.25})";
    std::string tiles = Tiles("[0, -1]", "tiles/t_0_-1.json", Sha(TileText{}.Text()));
    std::string extra;

    [[nodiscard]] static std::string Tiles(const std::string& at, const std::string& file, const std::string& sha,
                                           const std::string& method = "\"some way\"") {
        return "[{\"at\": " + at + ", \"file\": \"" + file + "\", \"sha256\": \"" + sha + "\", \"method\": " + method + "}]";
    }
    [[nodiscard]] std::string Text() const {
        return "{\"schema\": " + schema + ", \"version\": " + version + ", \"map_sha256\": " + map +
               ", \"settings_sha256\": " + settings + ", \"build_version\": " + build + ", \"body\": " + body +
               ", \"unit\": " + unit + ", \"tiles\": " + tiles + extra + "}";
    }
};

} // namespace navigation_test
