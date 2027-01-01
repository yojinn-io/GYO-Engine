#pragma once

// The skies an arena can stand under (pvp-map-sky declaration 3.2): an arena file names one by its id (sim::ArenaContent
// ::sky), this list says what each looks like. The picture's alone: the Match does not read it, and no digest has it.
// Content, so it is edited without code: skies/skies.json.

#include "object_fps_pvp/sim/Arena.hpp"

#include "engine/math/linear/Vec3.hpp"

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

// A number, or a few, that the shader of a sky's material takes by this name.
struct SkyNumbers final {
    std::string name;
    std::vector<double> values;
};

// The fog of the arena at one moment of the round, thicker with the distance's square.
struct SkyFog final {
    // Of the round's time limit: 0 its start, 1 its end.
    float at = 0.0F;
    // Linear light, 0 to 1.
    GYO::Engine::Math::Vec3 color{};
    // Per metre; 0: none.
    float density = 0.0F;
};

// How a changing sky looks at one moment of the round, and the light it gives the arena.
struct SkyLook final {
    // As a fog's.
    float at = 0.0F;
    std::vector<SkyNumbers> numbers;
    SkyLight light;
    // Of the light: a look after the limit has the light of the course's last look, so much of it.
    float lightScale = 1.0F;
};

// Numbers that grow twice as fast every so many seconds and have these values at the last look after the limit. They do it all
// the round, on top of its looks, so there is no moment at which it starts: it is seen for some doublings before the limit.
struct SkySurge final {
    float doublesSeconds = 0.0F;
    std::vector<SkyNumbers> to;
};

// How far the camera shakes at one moment.
struct SkyCameraShake final {
    float at = 0.0F;
    float degrees = 0.0F;
};

// What a changing sky goes through once the time limit is reached, before the player sees what comes next.
struct SkyAfterLimit final {
    float seconds = 0.0F;
    // `at` is of these seconds. The first is the course's last look, at 0.
    std::vector<SkyLook> looks;
    // Likewise from the fog's last (empty: none before and none here; none before: the first is written, at 0).
    std::vector<SkyFog> fog;
    // None: every number goes by the looks alone.
    std::optional<SkySurge> surge{};
    // Empty: the camera is steady. From the last on it stands still, as it was then.
    std::vector<SkyCameraShake> cameraShake{};
};

// Either one picture, or a material whose look changes with the round (SkyCourse.hpp).
struct Sky final {
    std::string id;
    // The cube's asset id (empty: the sky has a material).
    std::string image;
    // cd/m^2 (none: render's own, Skybox::brightness).
    std::optional<float> brightness;
    // Turned about the world's Y axis.
    float rotationDegrees = 0.0F;
    // None: the sky is seen and lights nothing (the arena's things show their own colours).
    std::optional<SkyLight> light{};
    // The material's asset id (empty: the sky has a picture), and its looks: the first at 0, each later than the one before,
    // all with the same numbers.
    std::string material{};
    std::vector<SkyLook> course{};
    // The arena's fog under a changing sky (empty: none), with times of its own, so that one is moved without the other:
    // the first at 0, each later than the one before.
    std::vector<SkyFog> fog{};
    // None: what comes next is shown at once.
    std::optional<SkyAfterLimit> afterLimit{};
    // The show of the time limit reached: a timeline's asset id (empty: none). It may begin before the limit, and what it says
    // goes over what the sky itself does (client/ShowView.hpp).
    std::string timeUpShow{};
};

// skies/skies.json (version 1).
struct SkySettings final {
    std::vector<Sky> skies;
};

// nullopt with error: a member it does not know or of the wrong kind, an empty id or image, an id written twice, a
// brightness that is not finite and positive, a rotation that is not finite; a light without both its cubes, with an
// intensity that is not finite and positive or a desaturation outside 0 to 1; a sky with both a picture and a material; one
// with a material and a brightness, a rotation or a light of its own (its looks say them), or without a course; a course
// or a fog that is empty, does not start at 0, does not go forward or goes beyond 1; looks that differ in their numbers'
// names or count; a fog's density below 0 or a colour outside 0 to 1; an after_limit without positive seconds or a course,
// whose looks or fogs do not go forward from after 0 up to 1, or whose looks give a number the course does not have (one they
// leave out stays the course's last), a light or a negative light_scale; a surge without positive seconds, of a number the
// course does not have or a look after the limit gives; a time_up_show that is empty, or without an after_limit. What is wrong in a course or a fog is said with the sky, which entry of the list (from
// 1) and the member.
[[nodiscard]] std::optional<SkySettings> ParseSkySettings(const std::string& text, std::string& error);

// The sky an arena names (nullptr: it names none, or one the list does not have).
[[nodiscard]] const Sky* SkyOf(const sim::ArenaContent& arena, const SkySettings& settings) noexcept;

// The arenas that name a sky the list does not have, one line each (they show the clear colour).
[[nodiscard]] std::vector<std::string> SkyProblems(std::span<const sim::ArenaContent> arenas, const SkySettings& settings);

} // namespace object_fps_pvp::present
