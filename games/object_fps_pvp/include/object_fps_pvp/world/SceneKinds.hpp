#pragma once

// The kinds of object a scene file places (map-is-map declaration 3.2): doors, targets, pickup points, monsters. A scene object is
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

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/data/PlacedSound.hpp"
#include "object_fps_pvp/data/Refusal.hpp"
#include "object_fps_pvp/data/Words.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/BodySize.hpp"
#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/LootTables.hpp"
#include "object_fps_pvp/world/MonsterSpawns.hpp"
#include "object_fps_pvp/world/SceneSolid.hpp"

#include "engine/json/Document.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <any>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
using data::Words;

// What a kind read from one object of a scene file: the digest of the values it read (into the scene digest), what it
// puts on the object's entity (its components, before the first frame; the scene's glue decides the entity:
// world/Scene.hpp SceneEntity), the timelines it names (asset ids: a Client loads them with the game screen, as the
// scene's assets; cutscene product-deploy-shot J2), the names it is shown by (DisplayName ids: a Client tells which its
// lines do not write) and what it sounds like (a Client's too: it is loaded as the timelines are).
struct SceneData final {
    std::uint64_t digest = 0;
    std::function<void(K::World&, K::EntityId)> put;
    std::vector<std::string> timelines{};
    std::vector<std::string> names{};
    std::optional<data::PlacedSound> sound{};
    // Of a kind that is on or off (SceneKind::onOff): how the object writes it starts (none: it does not write it).
    std::optional<bool> startsOn{};
    // What the kind's link reads again (empty: it has none, or needs nothing of this object). Only the kind knows its type.
    std::any read{};
    // What it stops bodies with (none: they pass). Of what the digest has, but for a monster that never moves: its box is in
    // its character's file.
    std::optional<SceneSolid> solid{};
};

// A listed file that did not read (a loot table, a monster's spawn): what names it is not wrong for that. id: none when
// not even that reads, and any id not found may be its.
struct UnreadRecord final {
    std::optional<std::string> id;
    // The file that is wrong (from the content's root): its own, or the one it was not read because of.
    std::string because;
};

struct PropModel;
// What the prop model of an asset id takes up (world/Props.hpp). Throws std::exception, data::FieldRefused of the field at
// that names it, for one the game does not take.
using PropModels = std::function<std::shared_ptr<const PropModel>(const std::string& id, const std::string& at)>;

// The content's tables a scene's objects may name something of: a kind that names another table is a member here, not
// another parameter of every kind's reader.
struct SceneTables final {
    ItemTables items;
    std::span<const LootTable> loot;
    std::span<const MonsterSpawn> monsterSpawns;
    std::span<const UnreadRecord> unreadLoot{};
    std::span<const UnreadRecord> unreadSpawns{};
    // Every kind the spawns name (MonsterSpawn::character).
    std::span<const character::CharacterDefinition> characters{};
    // Every brain the spawns name (MonsterSpawn::brain).
    std::span<const sim::Brain> brains{};
    // Empty: there are none.
    PropModels propModel{};
};

// What keeps a scene file, or one of its objects, from being read. Its member is one of the object's data, or of the
// object itself ("on.used[0].action").
using SceneProblem = data::Refusal;

// Reads one object of a scene file of the kind (its data, an object), against the tables it may name. nullopt with
// problem saying what was wrong (the object it is of is the scene's to say).
using SceneReader = std::function<std::optional<SceneData>(const GYO::Engine::Json::ObjectView& data, const SceneTables& tables,
                                                          SceneProblem& problem)>;

// Where a scene stands and who walks in it: what a kind's link holds the whole file against.
struct SceneSite final {
    const sim::ArenaContent& arena;
    // The players' body.
    const sim::BodySize& player;
};

// What a link found wrong: the object at fault (its place in the file) and what is wrong with it.
struct SceneFault final {
    std::size_t object = 0;
    std::string what;
    // As SceneProblem's.
    std::string member{};
    std::optional<Words> message{};
};

struct SceneContent;
// What one object alone cannot tell, once every object of the file is read: whether the one it names is there, how far it
// is from the others and the map. It also finishes the objects that need one another (their put).
using SceneLink = std::function<std::optional<SceneFault>(SceneContent& scene, const SceneSite& site)>;

// Something that happens to an object of a kind, and something it does when asked: by the names an "on" writes
// (scene-format 3.1), with the editor's words for them.
struct KindEvent final {
    std::string name;
    Words label;
};
struct KindAction final {
    std::string name;
    Words label;
    // It is done to the player that uses the thing (a search, a page, a way out), so it can only follow from a use.
    bool usedOnly = false;
};

struct SceneKind final {
    // Its name (ASCII, as the game's names): an object's "set" in a scene file.
    std::string name;
    // Its registration: components, net, authority, Systems.
    std::function<void(O::WorldSetup&)> build;
    // Its objects in a scene file.
    SceneReader readScene;
    // Over the whole file (empty: its objects stand alone).
    SceneLink link{};
    // It can be used: it has the event "used", and its first action is what that does when nothing is written.
    bool usable = false;
    // What else happens to it, and what it does; each in the order its kind's code knows them by (world/Bindings.hpp).
    std::vector<KindEvent> events{};
    std::vector<KindAction> actions{};
    // Its things are on or off (world/OnOff.hpp), and one may have another's state (its object's "state"): MakeOnOff
    // says so.
    bool onOff = false;
    std::string starts{}; // the field startsOn is read from
};

// Makes a kind one whose things are on or off: its events and actions begin with these, in OnOffEvent's and OnOffAction's
// order, before any of its own. Its readScene gives SceneData::startsOn.
struct OnOffWords final {
    KindEvent turnedOn, turnedOff;
    KindAction toggle, turnOn, turnOff;
    std::string starts{};
};
void MakeOnOff(SceneKind& kind, OnOffWords words);

// The "used" event, of every usable kind.
[[nodiscard]] const KindEvent& UsedEvent();

// The game's own kinds, in registration order. A test may give its own table to LoadGameContent.
[[nodiscard]] const std::vector<SceneKind>& SceneKinds();

} // namespace object_fps_pvp::world
