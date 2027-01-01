#pragma once

// What a map's walkable surfaces are baked with (maps-src/<terrain>.nav.json, version 2: navigation.zh-Hant.md, "The
// tool"), made by the game: only it knows how much room a door takes, and where it is when it is open. Asked for by
// gyo_object_fps_pvp-inspect nav-settings, and made again by every check, to tell whether the map has changed since
// (world/NavCheck.hpp).

#include "object_fps_pvp/data/Words.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/ContentRead.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/SceneSolid.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::world {

struct NavSolid final {
    // Its id in the scene; none: the arena's floor.
    std::optional<std::uint32_t> object;
    SceneSolid solid;
};

// All that stops a body on an arena besides its terrain: its floor, then its scene's objects by their ids.
[[nodiscard]] std::vector<NavSolid> NavSolidsOf(const sim::ArenaContent& arena, const SceneContent& scene);

// One of settings, notNeeded, refused and problems.
struct NavAnswer final {
    // The settings file's text (empty: there is none).
    std::string settings;
    // The bodies it names, each once; refused for what stands on the map, those it would.
    std::vector<std::string> bodies{};
    // The arena has nothing to bake: no scene, or neither a monster that walks nor a surface.
    std::optional<Words> notNeeded{};
    std::optional<Words> refused{};
    // The content does not read.
    std::vector<ContentProblem> problems{};
    // A kind of monster that walks and fits no body of the table, at the first point it comes out of.
    struct LeftOut final {
        std::uint32_t object = 0;
        std::string character;
    };
    std::vector<LeftOut> leftOut{};
};

// Of the arena in this file (from the content's root, "maps/pvp_arena.json"); nullopt: maps/arenas.json does not list it.
[[nodiscard]] std::optional<NavAnswer> AskNavSettings(const std::string& root, const std::vector<SceneKind>& kinds, const std::string& arenaFile);

// As the editor reads it: {"settings"}, {"not_needed"}, {"refused"} or {"problems"}, with "left_out".
[[nodiscard]] std::string NavAnswerText(const NavAnswer& answer);

} // namespace object_fps_pvp::world
