#pragma once

// A scene file (scenes/*.json; the data contract games/object_fps_pvp/docs/scene-format.zh-Hant.md): what furnishes an
// arena -- doors and the like -- apart from its map (the map is the bare walls, the scene what stands in them). The
// format is the game's: each object is of a scene kind (world/SceneKinds.hpp), whose readScene reads its data. Every
// object is played, whatever rules the match plays with (map-is-map declaration 3.2). Both ends read the same
// file, so an object's entity has the same id at both ends (SceneEntity): a scene's objects are not spawned over the
// wire, they are put at every end before the first frame.

#include "object_fps_pvp/world/Bindings.hpp"
#include "object_fps_pvp/world/OnOff.hpp"
#include "object_fps_pvp/world/PortalRooms.hpp"
#include "object_fps_pvp/world/PropGroup.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// The entities of a scene's objects: SceneEntity(id) = kSceneEntityBase + id, id 1 to kMaxSceneObjectId. Outside the
// allotter ranges (kMatchIds, kClientIds, a Client's kFrameIds) and the game's fixed ids (3'000'001 to 3'000'035).
inline constexpr K::EntityId kSceneEntityBase = 3'100'000;
inline constexpr std::uint32_t kMaxSceneObjectId = 99'999;

[[nodiscard]] constexpr K::EntityId SceneEntity(const std::uint32_t id) noexcept { return kSceneEntityBase + id; }

// One act of an "on": the object it asks, by its id, and one of that object's actions, by its name.
struct WrittenAct final {
    std::uint32_t target = 0;
    std::string action;
};
void HashValue(K::Hasher&, const WrittenAct&);
// By the event's name; in each, the file's order.
using WrittenBindings = std::map<std::string, std::vector<WrittenAct>>;

// One object: its id in the scene (its stable identity: a tool never gives a removed one's id to another), the name of
// its kind and what the kind's reader read.
struct SceneObject final {
    std::uint32_t id = 0;
    std::string kind;
    SceneData data;
    // Its "on" as written, and joined to the objects it names (LinkScene; empty before).
    WrittenBindings on{};
    Bindings bindings{};
    // The object whose state it has (its "state"; none: its own), and how it starts (none: its kind is not on or off; before
    // LinkScene as it is written).
    std::optional<std::uint32_t> stateOf{};
    std::optional<OnOffStart> onOff{};
};

// A scene as read: its id and its objects in the file's order. An arena without a scene has none (an empty id).
struct SceneContent final {
    std::string id;
    std::vector<SceneObject> objects;
    // The rooms its portals lead into (LinkScene; none before).
    PortalRooms portalRooms{};
    // Its props as the colliders they are (LinkScene; none before).
    std::vector<PropGroup> propGroups{};
};

// A scene file as far as it reads: without a problem, all of it.
struct SceneRead final {
    SceneContent scene;
    // Every object that does not read, in the file's order, each with the first thing wrong with it; or the one thing that
    // keeps the file itself from being read.
    std::vector<SceneProblem> problems;
};
[[nodiscard]] SceneRead ReadScene(std::string_view text, const std::vector<SceneKind>& kinds, const SceneTables& tables);

// Reads a scene file with the kinds' table, against the tables its objects may name (SceneKinds.hpp's SceneTables).
// nullopt with error, ReadScene's first problem, naming the object (its index and id) and what was wrong: a member missing or of the wrong kind,
// the version is not 1, the id is not 1 to 64 characters, an object's id is not 1 to kMaxSceneObjectId or is another
// object's, its kind is not in the table, what the kind's reader says, a member no object has, or an event the kind does not.
[[nodiscard]] std::optional<SceneContent> ParseScene(std::string_view text, const std::vector<SceneKind>& kinds, const SceneTables& tables,
                                                     std::string& error);

// The second half of reading a scene, when every object is read: what the objects' "state" and "on" name, then each kind's link, in
// the kinds' order. The first thing wrong, naming the object; none: linked. A scene is put into a World only after it.
[[nodiscard]] std::optional<SceneProblem> LinkScene(SceneContent& scene, const std::vector<SceneKind>& kinds, const SceneSite& site);

// The scene's digest (MatchInfo::sceneDigest): every object, each by its id, its kind's name and the digest of what its
// reader read, and its "state" and its "on" when it writes them; a scene without objects has the empty one's digest.
[[nodiscard]] std::uint64_t SceneDigest(const SceneContent& scene);

// Puts every object into a World (on SceneEntity of its id: how it starts when it is on or off, then its reader's put, and
// its Bindings when it writes an "on"), in the file's order; the entities it put.
std::vector<K::EntityId> PutScene(const SceneContent& scene, K::World& world);

} // namespace object_fps_pvp::world
