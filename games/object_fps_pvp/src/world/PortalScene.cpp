#include "object_fps_pvp/world/PortalScene.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/PortalRooms.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "world/FieldTable.hpp"
#include "world/Placeables.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/portal/Portal.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <any>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
namespace P = GYO::Engine::Physics3d;
namespace PT = GYO::Engine::Portal;
namespace T = GYO::Engine::Transform;

namespace {

// Where the editor starts to number them, each kind on its own (scene-format, the ids).
constexpr std::uint32_t kFirstShell = 901;
constexpr std::uint32_t kFirstRoom = 951;
// Past half of a body, how much more floor the space behind a doorway has: a step ends there before it comes out.
constexpr float kBehindSlack = 0.1F;
// How far a room is from the map and from every other room, so that neither is ever seen from the other but through a
// portal: more than the game's camera sees.
constexpr float kApart = 200.0F;

// ---- One object

DoorwaySize ReadOpening(const Json::Value& value, const std::string& at, const SceneTables&) {
    const auto array = value.AsArray();
    if (!array || array.value().Size() != 2) throw std::runtime_error(at + " is not two numbers");
    float read[2]{};
    std::size_t i = 0;
    for (const auto item : array.value()) read[i++] = data::Positive(item, at);
    return DoorwaySize{read[0], read[1]};
}

const FieldTable<PortalShell>& ShellTable() {
    static const FieldTable<PortalShell> table =
        FieldTable<PortalShell>()
            .Position("at", &PortalShell::at, {"入口の位置", "Doorway"})
            .Angle("yaw", &PortalShell::yaw, {"向き", "Direction"}, {.initial = 0.0})
            .Size("size", &PortalShell::size, {"外側の大きさ", "Outside size"}, {1.6, 2.7, 1.6})
            .Raw("opening", &PortalShell::opening, {"入口の幅と高さ", "Opening"}, &ReadOpening, std::array<double, 2>{0.9, 2.1})
            .Color("color", &PortalShell::color, {"色", "Color"}, {0.16, 0.27, 0.45})
            .Integer("to", &PortalShell::to, {"行き先の部屋", "Leads to"}, kFirstRoom, {.min = 1, .max = kMaxSceneObjectId},
                     "to is not the id of an object");
    return table;
}

const FieldTable<PortalRoom>& RoomTable() {
    static const FieldTable<PortalRoom> table =
        FieldTable<PortalRoom>()
            .Position("at", &PortalRoom::at, {"入口の位置", "Doorway"})
            .Angle("yaw", &PortalRoom::yaw, {"向き", "Direction"}, {.initial = 0.0})
            .Size("size", &PortalRoom::size, {"内側の大きさ", "Inside size"}, {16.0, 6.0, 16.0})
            .Color("floor_color", &PortalRoom::floorColor, {"床の色", "Floor color"}, {0.32, 0.34, 0.38})
            .Color("wall_color", &PortalRoom::wallColor, {"壁の色", "Wall color"}, {0.55, 0.6, 0.66})
            .Color("ceiling_color", &PortalRoom::ceilingColor, {"天井の色", "Ceiling color"}, {0.75, 0.78, 0.82});
    return table;
}

// What a World gets of an object no link has finished: nothing it could stand on.
void PutUnlinked(K::World&, K::EntityId) { GYO_ASSERT(false && "a scene is put after LinkScene"); }

void HashPlace(K::Hasher& h, const Math::Vec3& at, const float yaw, const Math::Vec3& size) {
    for (const float value : {at.x, at.y, at.z, yaw, size.x, size.y, size.z}) HashValue(h, value);
}

// The colors are the picture's: two ends of other colors play together, as a door's do.
std::optional<SceneData> ReadShell(const Json::ObjectView& data, const SceneTables& tables, std::string& error) {
    PortalShell shell;
    try {
        shell = ShellTable().Read(data, tables, "a portal shell");
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.portal_shell/1"));
    HashPlace(h, shell.at, shell.yaw, shell.size);
    HashValue(h, shell.opening.width);
    HashValue(h, shell.opening.height);
    HashValue(h, shell.to);
    return SceneData{.digest = Digest64(h), .put = &PutUnlinked, .read = shell};
}

std::optional<SceneData> ReadRoom(const Json::ObjectView& data, const SceneTables& tables, std::string& error) {
    PortalRoom room;
    try {
        room = RoomTable().Read(data, tables, "a portal room");
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.portal_room/1"));
    HashPlace(h, room.at, room.yaw, room.size);
    return SceneData{.digest = Digest64(h), .put = &PutUnlinked, .read = room};
}

// How far back the space behind a shell's doorway goes, and so the one behind its room's.
float BehindOf(const PortalShell& shell) { return shell.size.z - kPortalWall; }

// ---- Where they stand

T::Transform FacingAt(const Math::Vec3& at, const float yaw) {
    T::Transform pose;
    pose.translation = at;
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, yaw);
    return pose;
}

// A room's doorway opens into it: half a turn from the way the data says it faces, exactly (a yaw with pi added would not
// be).
T::Transform IntoRoom(const PortalRoom& room) {
    T::Transform pose = FacingAt(room.at, room.yaw);
    pose.rotation = Math::Multiply(pose.rotation, Math::Quaternion{0.0F, 1.0F, 0.0F, 0.0F});
    return pose;
}

// ---- The whole file

std::string Metres(const float value) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f", static_cast<double>(value));
    return text;
}

// The circle on the ground around a room, its walls and the space behind its doorway included.
struct Around final {
    float x = 0.0F;
    float z = 0.0F;
    float radius = 0.0F;
};
Around AroundOf(const PortalRoom& room, const float behind) {
    const Math::Vec3 middle = room.at + Math::Rotate(IntoRoom(room).rotation, Math::Vec3{0.0F, 0.0F, 0.5F * (room.size.z - behind)});
    return Around{middle.x, middle.z, std::hypot(0.5F * room.size.x, 0.5F * (room.size.z + behind)) + kPortalWall};
}
float FromMap(const Around& room, const sim::ArenaContent& arena) {
    const float x = room.x - std::clamp(room.x, 0.0F, arena.width);
    const float z = room.z - std::clamp(room.z, 0.0F, arena.depth);
    return std::hypot(x, z) - room.radius;
}

// A room, its place in the file and the one shell that leads into it.
struct Pair final {
    std::size_t roomAt = 0;
    std::size_t shellAt = 0;
    PortalRoom room;
    PortalShell shell;
};

// What is wrong with a shell's doorway (none: nothing).
std::optional<std::string> WrongOpening(const PortalShell& shell, const PortalRoom& room, const sim::BodySize& player) {
    if (shell.opening.width < 2.0F * player.radius || shell.opening.height < player.height) {
        return "opening is smaller than a player (" + Metres(2.0F * player.radius) + " x " + Metres(player.height) + " m)";
    }
    if (!(shell.opening.width < shell.size.x - 2.0F * kPortalWall) || !(shell.opening.height < shell.size.y - kPortalWall)) {
        return "opening leaves nothing of the front of its size (its walls are " + Metres(kPortalWall) + " m)";
    }
    if (!(shell.opening.width < room.size.x) || !(shell.opening.height < room.size.y)) {
        return "opening is not smaller than the wall of its room (" + std::to_string(shell.to) + ")";
    }
    const float least = 2.0F * player.radius + kBehindSlack + kPortalWall;
    if (shell.size.z < least) return "size is less than " + Metres(least) + " m deep: a player goes through half at a time";
    return std::nullopt;
}

// ... with its room, against the map and the pairs before it.
std::optional<std::string> WrongPlace(const Pair& pair, const std::span<const Pair> before, const sim::ArenaContent& arena) {
    if (!(pair.room.at.y > arena.killHeight)) return "at is not above the arena's kill height";
    if (arena.floor && pair.room.at.y < *arena.floor) return "at is below the arena's floor";
    const Around own = AroundOf(pair.room, BehindOf(pair.shell));
    if (FromMap(own, arena) < kApart) return "at is less than " + Metres(kApart) + " m from the map";
    for (const Pair& other : before) {
        const Around theirs = AroundOf(other.room, BehindOf(other.shell));
        if (std::hypot(own.x - theirs.x, own.z - theirs.z) - own.radius - theirs.radius < kApart) {
            return "at is less than " + Metres(kApart) + " m from the room " + std::to_string(other.shell.to);
        }
    }
    return std::nullopt;
}

SceneFault Fault(const std::size_t object, std::string what) { return SceneFault{object, std::move(what)}; }

// Gives an object its walls and its place.
std::optional<std::string> Finish(SceneObject& object, const std::vector<Math::Aabb>& walls, const T::Transform& pose) {
    auto built = P::BoxSet::Build(walls);
    if (!built) return "its walls: " + built.error().message;
    object.data.put = [collider = P::Collider{P::Shape{std::move(built).value()}}, pose](K::World& world, const K::EntityId entity) {
        world.Insert(entity, collider);
        world.Insert(entity, pose);
    };
    return std::nullopt;
}

// Puts a shell and its room together, in the file and in the scene's rooms.
std::optional<SceneFault> Join(SceneContent& scene, const Pair& pair) {
    SceneObject& shell = scene.objects[pair.shellAt];
    SceneObject& room = scene.objects[pair.roomAt];
    const T::Transform out = FacingAt(pair.shell.at, pair.shell.yaw);
    const T::Transform in = IntoRoom(pair.room);
    if (auto wrong = Finish(shell, ShellWalls(pair.shell), out)) return Fault(pair.shellAt, std::move(*wrong));
    const RoomWalls inside = RoomWallsOf(pair.room, pair.shell);
    std::vector<Math::Aabb> roomWalls{inside.floor, inside.ceiling};
    roomWalls.insert(roomWalls.end(), inside.sides.begin(), inside.sides.end());
    if (auto wrong = Finish(room, roomWalls, in)) return Fault(pair.roomAt, std::move(*wrong));
    const auto opening = [&](const T::Transform& at) { return PT::OpeningOf(PT::Portal{0, pair.shell.opening.width, pair.shell.opening.height}, at); };
    auto from = opening(out);
    if (!from) return Fault(pair.shellAt, "at or yaw: " + from.error().message);
    auto to = opening(in);
    if (!to) return Fault(pair.roomAt, "at or yaw: " + to.error().message);
    const auto way = PT::PassageOf(*from, *to), back = PT::PassageOf(*to, *from);
    GYO_ASSERT(way && back && "both openings are the shell's");
    const Math::Vec3& size = pair.shell.size;
    scene.portalRooms.pairs.push_back(PortalPair{
        .in = *way,
        .out = *back,
        .room = RoomSpace{*to, pair.room.size, BehindOf(pair.shell)},
        .shell = ShellBox{SceneEntity(shell.id), P::Cuboid{size * 0.5F},
                          P::Pose{out.translation + Math::Rotate(out.rotation, Math::Vec3{0.0F, 0.5F * size.y, -0.5F * size.z}), out.rotation}}});
    return std::nullopt;
}

// The object a shell leads into (nullptr: none of this scene, or no room).
const SceneObject* RoomOf(const SceneContent& scene, const PortalShell& shell) {
    const auto named = std::ranges::find_if(scene.objects, [&](const SceneObject& object) { return object.id == shell.to; });
    return named != scene.objects.end() && std::any_cast<PortalRoom>(&named->data.read) != nullptr ? &*named : nullptr;
}

// The shells and the rooms of the whole file, paired and each checked against the other, the map and the other rooms.
std::optional<SceneFault> LinkPortals(SceneContent& scene, const SceneSite& site) {
    scene.portalRooms = {};
    std::vector<Pair> pairs;
    for (std::size_t i = 0; i < scene.objects.size(); ++i) {
        const auto* shell = std::any_cast<PortalShell>(&scene.objects[i].data.read);
        if (shell == nullptr) continue;
        const SceneObject* named = RoomOf(scene, *shell);
        if (named == nullptr) return Fault(i, "to " + std::to_string(shell->to) + " is no portal room of this scene");
        const auto& room = *std::any_cast<PortalRoom>(&named->data.read);
        const auto roomAt = static_cast<std::size_t>(named - scene.objects.data());
        const auto taken = std::find_if(pairs.begin(), pairs.end(), [&](const Pair& pair) { return pair.roomAt == roomAt; });
        if (taken != pairs.end()) {
            return Fault(i, "to " + std::to_string(shell->to) + " is the room another shell leads into (" +
                                std::to_string(scene.objects[taken->shellAt].id) + ")");
        }
        if (auto wrong = WrongOpening(*shell, room, site.player)) return Fault(i, std::move(*wrong));
        pairs.push_back(Pair{roomAt, i, room, *shell});
    }
    for (std::size_t i = 0; i < pairs.size(); ++i) {
        if (auto wrong = WrongPlace(pairs[i], std::span(pairs).first(i), site.arena)) return Fault(pairs[i].roomAt, std::move(*wrong));
    }
    for (const Pair& pair : pairs) {
        if (auto wrong = Join(scene, pair)) return wrong;
    }
    // A room no shell leads into is left out: nobody can see it or get there, and a map is made with the one before the
    // other. After Join: the pairs hold places in the list.
    std::erase_if(scene.objects, [&](const SceneObject& object) {
        return std::any_cast<PortalRoom>(&object.data.read) != nullptr &&
               std::none_of(pairs.begin(), pairs.end(), [&](const Pair& pair) { return pair.shell.to == object.id; });
    });
    return std::nullopt;
}

} // namespace

std::vector<Math::Aabb> ShellWalls(const PortalShell& shell) {
    const float side = 0.5F * shell.size.x, inner = side - kPortalWall, post = 0.5F * shell.opening.width;
    const float top = shell.size.y, under = top - kPortalWall, back = -shell.size.z;
    return {{{-side, 0.0F, back}, {-inner, top, 0.0F}},
            {{inner, 0.0F, back}, {side, top, 0.0F}},
            {{-inner, 0.0F, back}, {inner, top, back + kPortalWall}},
            {{-inner, under, back + kPortalWall}, {inner, top, 0.0F}},
            {{-inner, 0.0F, -kPortalWall}, {-post, under, 0.0F}},
            {{post, 0.0F, -kPortalWall}, {inner, under, 0.0F}},
            {{-post, shell.opening.height, -kPortalWall}, {post, under, 0.0F}}};
}

RoomWalls RoomWallsOf(const PortalRoom& room, const PortalShell& shell) {
    const float side = 0.5F * room.size.x, outer = side + kPortalWall, post = 0.5F * shell.opening.width;
    const float top = room.size.y, depth = room.size.z;
    return {.floor = {{-outer, -kPortalWall, -BehindOf(shell)}, {outer, 0.0F, depth + kPortalWall}},
            .ceiling = {{-outer, top, -kPortalWall}, {outer, top + kPortalWall, depth + kPortalWall}},
            .sides = {{{-outer, 0.0F, -kPortalWall}, {-side, top, depth + kPortalWall}},
                      {{side, 0.0F, -kPortalWall}, {outer, top, depth + kPortalWall}},
                      {{-side, 0.0F, depth}, {side, top, depth + kPortalWall}},
                      {{-side, 0.0F, -kPortalWall}, {-post, top, 0.0F}},
                      {{post, 0.0F, -kPortalWall}, {side, top, 0.0F}},
                      {{-post, shell.opening.height, -kPortalWall}, {post, top, 0.0F}}}};
}

std::vector<LinkedPortal> PortalsOf(const SceneContent& scene) {
    std::vector<LinkedPortal> portals;
    for (const SceneObject& object : scene.objects) {
        const auto* shell = std::any_cast<PortalShell>(&object.data.read);
        if (shell == nullptr) continue;
        const SceneObject* named = RoomOf(scene, *shell);
        GYO_ASSERT(named != nullptr && "LinkScene refuses a shell without its room");
        const auto& room = *std::any_cast<PortalRoom>(&named->data.read);
        portals.push_back(LinkedPortal{SceneEntity(object.id), SceneEntity(named->id), *shell, room, FacingAt(shell->at, shell->yaw), IntoRoom(room)});
    }
    return portals;
}

Placeable PlaceablePortalShell() {
    return {.kind = kPortalShellsKind,
            .label = {"別の部屋へ通じる箱", "Box leading to a room"},
            .icon = "door",
            .firstId = kFirstShell,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = "size", .pivot = {0.5, 0.0, 1.0}, .color = "color"},
            .fields = ShellTable().Notes()};
}

Placeable PlaceablePortalRoom() {
    return {.kind = kPortalRoomsKind,
            .label = {"箱の中の部屋", "Room inside a box"},
            .icon = "prop",
            .firstId = kFirstRoom,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = "size", .pivot = {0.5, 0.0, 1.0}, .color = "wall_color"},
            .fields = RoomTable().Notes()};
}

SceneKind PortalShellsKind() {
    SceneKind kind;
    kind.name = kPortalShellsKind;
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadShell;
    // Both kinds': the pairs, and the rooms left over.
    kind.link = &LinkPortals;
    return kind;
}

SceneKind PortalRoomsKind() {
    SceneKind kind;
    kind.name = kPortalRoomsKind;
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadRoom;
    return kind;
}

} // namespace object_fps_pvp::world
