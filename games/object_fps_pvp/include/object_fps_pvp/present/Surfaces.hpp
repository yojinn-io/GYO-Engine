#pragma once

// How the surfaces of the game's models take the light (pvp-map-sky declaration 4.3): a model file says its colours
// only, so which of its materials are metal, and how rough each is, is written here. The picture's alone: the Match does
// not read it. Content, so it is edited without code: surfaces/surfaces.json.

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::present {

struct Surface final {
    // 0 a mirror to 1 rough (perceptual); render's own default.
    float roughness = 0.5F;
    // 0 not a metal to 1 a metal.
    float metallic = 0.0F;

    friend bool operator==(const Surface&, const Surface&) = default;
};

// surfaces/surfaces.json (version 1).
struct SurfaceSettings final {
    // What is not listed: no metal, as rough as the file says.
    Surface other;
    // By model (its asset id), then by the material's name in the model's file.
    std::map<std::string, std::map<std::string, Surface, std::less<>>, std::less<>> models;
};

// nullopt with error: a member missing, not known or of the wrong kind, a roughness or a metallic outside 0 to 1, an
// empty model or name, a model or a model's material written twice.
[[nodiscard]] std::optional<SurfaceSettings> ParseSurfaceSettings(const std::string& text, std::string& error);

[[nodiscard]] Surface SurfaceOf(const SurfaceSettings& settings, std::string_view model, std::string_view material);

} // namespace object_fps_pvp::present
