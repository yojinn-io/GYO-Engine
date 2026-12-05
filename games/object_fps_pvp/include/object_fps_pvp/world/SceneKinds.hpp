#pragma once

// The kinds of object a scene file places (map-is-map declaration 3.2): doors, targets, pickup points. A scene object is
// the map's content, as its walls are: an arena whose scene places it has it, whatever rules the match plays with, and
// an arena whose scene places none has none. Every kind is registered in every World (its components, Replicate,
// authority and Systems: the net protocol hash and the consistency fingerprint do not depend on the arena); its
// Systems carry no condition of their own (world/GameSystems.hpp).
//
// A kind's registration is Bevy's Fn(&mut App) plugin (bevy_app/src/plugin.rs:96-99); its objects are what a scene
// spawns (Bevy's scene spawning, bevy_scene/src/spawn.rs:181 WorldSceneExt for World and :690 spawn_queued; Godot's
// PackedScene::instantiate). The kinds are
// registered after the core's registrations, in the table's order, so the core's authority registration numbers and
// wire ids do not move.

#include "object_fps_pvp/world/ItemTables.hpp"

#include "engine/json/Document.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;

// What a kind read from one object of a scene file: the digest of the values it read (into the scene digest), what it
// puts on the object's entity (its components, before the first frame; the scene's glue decides the entity:
// world/Scene.hpp SceneEntity), and the timelines it names (asset ids: a Client loads them with the game screen, as the
// scene's assets; cutscene product-deploy-shot J2).
struct SceneData final {
    std::uint64_t digest = 0;
    std::function<void(K::World&, K::EntityId)> put;
    std::vector<std::string> timelines{};
};

// A timeline of the content: its asset id and its length in seconds (both ends read the same file: the length of what an
// object names is in its digest).
struct TimelineLength final {
    std::string id;
    float seconds = 0.0F;
};

// The length of a timeline of the content, by its asset id; nullopt with error saying why (the content has no timeline
// of that id, or it does not read).
using TimelineSeconds = std::function<std::optional<float>(std::string_view id, std::string& error)>;

// What a scene's objects may name: the weapon and item tables, and the content's timelines (none given: no timeline).
struct SceneTables final {
    ItemTables items;
    TimelineSeconds timelineSeconds{};
};

// The timelines of a list, for SceneTables (an id not in it: no timeline).
[[nodiscard]] TimelineSeconds KnownTimelines(std::vector<TimelineLength> timelines);

// Reads one object of a scene file of the kind (its data, an object), against the tables it may name. nullopt with error
// naming what was wrong.
using SceneReader = std::function<std::optional<SceneData>(const GYO::Engine::Json::ObjectView& data, const SceneTables& tables,
                                                          std::string& error)>;

struct SceneKind final {
    // Its name (ASCII, as the game's names): an object's "set" in a scene file.
    std::string name;
    // Its registration: components, net, authority, Systems.
    std::function<void(O::WorldSetup&)> build;
    // Its objects in a scene file.
    SceneReader readScene;
};

// The game's own kinds, in registration order. A test may give its own table to LoadGameContent.
[[nodiscard]] const std::vector<SceneKind>& SceneKinds();

} // namespace object_fps_pvp::world
