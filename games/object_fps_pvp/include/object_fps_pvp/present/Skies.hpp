#pragma once

// The skies an arena can stand under (pvp-map-sky declaration 3.2): an arena file names one by its id (sim::ArenaContent
// ::sky), this list says what each looks like. The picture's alone: the Match does not read it, and no digest has it.
// Content, so it is edited without code: skies/skies.json.

#include "object_fps_pvp/sim/Arena.hpp"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace object_fps_pvp::present {

// The light a sky gives the arena's things: two cubes baked from it.
struct SkyLight final {
    // The cubes' asset ids: what a rough surface and what a shiny one sees of the sky.
    std::string diffuse;
    std::string specular;
    // cd/m^2 (none: render's own, EnvironmentMapLight::intensity).
    std::optional<float> intensity{};
    // The share of its colour the diffuse light loses, 0 to 1 (1: grey): a blue sky takes the colour out of a brown
    // wall the sun does not reach.
    float diffuseDesaturation = 0.0F;
};

struct Sky final {
    std::string id;
    // The cube's asset id.
    std::string image;
    // cd/m^2 (none: render's own, Skybox::brightness).
    std::optional<float> brightness;
    // Turned about the world's Y axis.
    float rotationDegrees = 0.0F;
    // None: the sky is seen and lights nothing (the arena's things show their own colours).
    std::optional<SkyLight> light{};
};

// skies/skies.json (version 1).
struct SkySettings final {
    std::vector<Sky> skies;
};

// nullopt with error: a member it does not know or of the wrong kind, an empty id or image, an id written twice, a
// brightness that is not finite and positive, a rotation that is not finite; a light without both its cubes, with an
// intensity that is not finite and positive or a desaturation outside 0 to 1.
[[nodiscard]] std::optional<SkySettings> ParseSkySettings(const std::string& text, std::string& error);

// The sky an arena names (nullptr: it names none, or one the list does not have).
[[nodiscard]] const Sky* SkyOf(const sim::ArenaContent& arena, const SkySettings& settings) noexcept;

// The arenas that name a sky the list does not have, one line each (they show the clear colour).
[[nodiscard]] std::vector<std::string> SkyProblems(std::span<const sim::ArenaContent> arenas, const SkySettings& settings);

} // namespace object_fps_pvp::present
