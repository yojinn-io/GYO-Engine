#pragma once

// Where an arena's walkable surfaces and their settings are, the settings made again from its content
// (object_fps_pvp/world/NavSettings.hpp), and whether the surfaces are still what they bake to (pvp-nav-recalculate
// declaration 4). The game plays a map whose surfaces are out of date all the same.

#include "object_fps_pvp/world/NavSettings.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "world/ContentReading.hpp"

#include "engine/asset/Catalog.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::world {

// Every body a surface can be baked for (version 1, the tool's too).
inline constexpr const char* kNavBodiesFile = "maps-src/nav_bodies.json";

class NavGathering final {
public:
    // Both outlive it.
    NavGathering(ContentReading& reading, const GameContent& content);

    [[nodiscard]] NavAnswer Gather(std::size_t arena) const;

    // The arena listed before it, with a scene too, that stands on the same terrain: the surfaces are the terrain's, so they
    // are that one's.
    [[nodiscard]] std::optional<std::size_t> TerrainOwner(std::size_t arena) const;
    // From the content's root; nullopt: the catalog does not have it.
    [[nodiscard]] std::optional<std::string> PathOf(const std::string& asset) const;
    [[nodiscard]] std::optional<std::string> SettingsPath(std::size_t arena) const;
    // The body a surface was baked for: the name of its folder.
    [[nodiscard]] std::optional<std::string> BodyOf(const std::string& surface) const;
    [[nodiscard]] const std::vector<GYO::Engine::Asset::CatalogEntry>& Registered() const noexcept { return registered_; }

private:
    ContentReading& reading_;
    const GameContent& content_;
    std::vector<GYO::Engine::Asset::CatalogEntry> registered_;
};

// Of every arena with a scene, in their order: that its map has changed since its surfaces were baked, or that none was
// although a monster would walk there; and of each kind of monster that fits no surface, the first point it comes out of.
// Of a scene that more than one arena has, each of these once. reading: what the terrain, the settings and
// the surfaces are read through.
[[nodiscard]] std::vector<ContentProblem> NavWarnings(ContentReading& reading, const GameContent& content);

} // namespace object_fps_pvp::world
