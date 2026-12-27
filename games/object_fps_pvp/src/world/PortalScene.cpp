#include "object_fps_pvp/world/PortalScene.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/PortalRooms.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "world/FieldTable.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/portal/Portal.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <any>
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

// How thick the walls of both are.
constexpr float kWall = 0.1F;
// Past half of a body, how much more floor the space behind a doorway has: a step ends there before it comes out.
constexpr float kBehindSlack = 0.1F;
// How far a room is from the map and from every other room, so that neither is ever seen from the other but through a
// portal: more than the game's camera sees.
constexpr float kApart = 200.0F;

// ---- One object

struct Opening final {
    float width = 0.0F;
    float height = 0.0F;
};

Opening ReadOpening(const Json::Value& value, const std::string& at, const SceneTables&) {
    const auto array = value.AsArray();
    if (!array || array.value().Size() != 2) throw std::runtime_error(at + " is not two numbers");
    float read[2]{};
    std::size_t i = 0;
    for (const auto item : array.value()) read[i++] = data::Positive(item, at);
    return Opening{read[0], read[1]};
}

struct ShellFields final {
    Math::Vec3 at{};
    float yaw = 0.0F;
    Math::Vec3 size{};
    Opening opening{};
    Math::Vec3 color{};
    std::int64_t to = 0;
};

const FieldTable<ShellFields>& ShellTable() {
    static const FieldTable<ShellFields> table =
        FieldTable<ShellFields>()
            .Position("at", &ShellFields::at, {"入口の位置", "Doorway"})
            .Angle("yaw", &ShellFields::yaw, {"向き", "Direction"}, {.initial = 0.0})
            .Size("size", &ShellFields::size, {"外側の大きさ", "Outside size"}, {1.6, 2.7, 1.6})
            .Raw("opening", &ShellFields::opening, {"入口の幅と高さ", "Opening"}, &ReadOpening)
            .Color("color", &ShellFields::color, {"色", "Color"}, {0.16, 0.27, 0.45})
            .Integer("to", &ShellFields::to, {"行き先の部屋", "Leads to"}, 951, {.min = 1, .max = kMaxSceneObjectId},
                     "to is not the id of an object");
    return table;
}

struct RoomFields final {
    Math::Vec3 at{};
    float yaw = 0.0F;
    Math::Vec3 size{};
    Math::Vec3 floorColor{};
    Math::Vec3 wallColor{};
    Math::Vec3 ceilingColor{};
};

const FieldTable<RoomFields>& RoomTable() {
    static const FieldTable<RoomFields> table =
        FieldTable<RoomFields>()
            .Position("at", &RoomFields::at, {"入口の位置", "Doorway"})
            .Angle("yaw", &RoomFields::yaw, {"向き", "Direction"}, {.initial = 0.0})
            .Size("size", &RoomFields::size, {"内側の大きさ", "Inside size"}, {16.0, 6.0, 16.0})
            .Color("floor_color", &RoomFields::floorColor, {"床の色", "Floor color"}, {0.32, 0.34, 0.38})
            .Color("wall_color", &RoomFields::wallColor, {"壁の色", "Wall color"}, {0.55, 0.6, 0.66})
            .Color("ceiling_color", &RoomFields::ceilingColor, {"天井の色", "Ceiling color"}, {0.75, 0.78, 0.82});
    return table;
}

// What a World gets of an object no link has finished: nothing it could stand on.
void PutUnlinked(K::World&, K::EntityId) { GYO_ASSERT(false && "a scene is put after LinkScene"); }

void HashPlace(K::Hasher& h, const Math::Vec3& at, const float yaw, const Math::Vec3& size) {
    for (const float value : {at.x, at.y, at.z, yaw, size.x, size.y, size.z}) HashValue(h, value);
}

// The colors are the picture's: two ends of other colors play together, as a door's do.
std::optional<SceneData> ReadShell(const Json::ObjectView& data, const SceneTables& tables, std::string& error) {
    ShellFields read;
    try {
        read = ShellTable().Read(data, tables, "a portal shell");
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    PortalShell shell{.at = read.at, .yaw = read.yaw, .size = read.size, .openingWidth = read.opening.width, .openingHeight = read.opening.height,
                      .color = read.color, .to = static_cast<std::uint32_t>(read.to)};
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.portal_shell/1"));
    HashPlace(h, shell.at, shell.yaw, shell.size);
    HashValue(h, shell.openingWidth);
    HashValue(h, shell.openingHeight);
    HashValue(h, shell.to);
    return SceneData{.digest = Digest64(h), .put = &PutUnlinked, .read = shell};
}

std::optional<SceneData> ReadRoom(const Json::ObjectView& data, const SceneTables& tables, std::string& error) {
    RoomFields read;
    try {
        read = RoomTable().Read(data, tables, "a portal room");
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    PortalRoom room{.at = read.at, .yaw = read.yaw, .size = read.size, .floorColor = read.floorColor, .wallColor = read.wallColor,
                    .ceilingColor = read.ceilingColor};
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.portal_room/1"));
    HashPlace(h, room.at, room.yaw, room.size);
    return SceneData{.digest = Digest64(h), .put = &PutUnlinked, .read = room};
}

// ---- The walls, in the doorway's own axes: the opening in the plane z = 0, +Z out of it towards whoever may walk in

// The shell's: behind its doorway, no floor of its own (the map's goes on in it).
std::vector<Math::Aabb> ShellWalls(const PortalShell& shell) {
    const float side = 0.5F * shell.size.x, inner = side - kWall, post = 0.5F * shell.openingWidth;
    const float top = shell.size.y, under = top - kWall, back = -shell.size.z;
    return {{{-side, 0.0F, back}, {-inner, top, 0.0F}},
            {{inner, 0.0F, back}, {side, top, 0.0F}},
            {{-inner, 0.0F, back}, {inner, top, back + kWall}},
            {{-inner, under, back + kWall}, {inner, top, 0.0F}},
            {{-inner, 0.0F, -kWall}, {-post, under, 0.0F}},
            {{post, 0.0F, -kWall}, {inner, under, 0.0F}},
            {{-post, shell.openingHeight, -kWall}, {post, under, 0.0F}}};
}

// The room's: in front of its doorway, the hole as large as the shell's, and the floor going on under the space behind.
std::vector<Math::Aabb> RoomWalls(const PortalRoom& room, const PortalShell& shell, const float behind) {
    const float side = 0.5F * room.size.x, outer = side + kWall, post = 0.5F * shell.openingWidth;
    const float top = room.size.y, depth = room.size.z;
    return {{{-outer, -kWall, -behind}, {outer, 0.0F, depth + kWall}},
            {{-outer, top, -kWall}, {outer, top + kWall, depth + kWall}},
            {{-outer, 0.0F, -kWall}, {-side, top, depth + kWall}},
            {{side, 0.0F, -kWall}, {outer, top, depth + kWall}},
            {{-side, 0.0F, depth}, {side, top, depth + kWall}},
            {{-side, 0.0F, -kWall}, {-post, top, 0.0F}},
            {{post, 0.0F, -kWall}, {side, top, 0.0F}},
            {{-post, shell.openingHeight, -kWall}, {post, top, 0.0F}}};
}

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
    return Around{middle.x, middle.z, std::hypot(0.5F * room.size.x, 0.5F * (room.size.z + behind)) + kWall};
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
    [[nodiscard]] float Behind() const { return shell.size.z - kWall; }
};

// What is wrong with a shell's doorway (none: nothing).
std::optional<std::string> WrongOpening(const PortalShell& shell, const PortalRoom& room, const sim::BodySize& player) {
    if (shell.openingWidth < 2.0F * player.radius || shell.openingHeight < player.height) {
        return "opening is smaller than a player (" + Metres(2.0F * player.radius) + " x " + Metres(player.height) + " m)";
    }
    if (!(shell.openingWidth < shell.size.x - 2.0F * kWall) || !(shell.openingHeight < shell.size.y - kWall)) {
        return "opening leaves nothing of the front of its size (its walls are " + Metres(kWall) + " m)";
    }
    if (!(shell.openingWidth < room.size.x) || !(shell.openingHeight < room.size.y)) {
        return "opening is not smaller than the wall of its room (" + std::to_string(shell.to) + ")";
    }
    const float least = 2.0F * player.radius + kBehindSlack + kWall;
    if (shell.size.z < least) return "size is less than " + Metres(least) + " m deep: a player goes through half at a time";
    return std::nullopt;
}

std::optional<std::string> WrongPlace(const Pair& pair, const std::vector<Pair>& pairs, const sim::ArenaContent& arena) {
    if (!(pair.room.at.y > arena.killHeight)) return "at is not above the arena's kill height";
    if (arena.floor && pair.room.at.y < *arena.floor) return "at is below the arena's floor";
    const Around own = AroundOf(pair.room, pair.Behind());
    if (FromMap(own, arena) < kApart) return "at is less than " + Metres(kApart) + " m from the map";
    for (const Pair& other : pairs) {
        if (&other == &pair) break;
        const Around theirs = AroundOf(other.room, other.Behind());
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
    if (auto wrong = Finish(room, RoomWalls(pair.room, pair.shell, pair.Behind()), in)) return Fault(pair.roomAt, std::move(*wrong));
    const auto opening = [&](const T::Transform& at) { return PT::OpeningOf(PT::Portal{0, pair.shell.openingWidth, pair.shell.openingHeight}, at); };
    auto from = opening(out);
    if (!from) return Fault(pair.shellAt, "at or yaw: " + from.error().message);
    auto to = opening(in);
    if (!to) return Fault(pair.roomAt, "at or yaw: " + to.error().message);
    PortalRooms& rooms = scene.portalRooms;
    for (const auto& [here, there] : {std::pair{*from, *to}, std::pair{*to, *from}}) {
        auto way = PT::PassageOf(here, there);
        GYO_ASSERT(way && "both openings are the shell's");
        rooms.doorways.push_back(here);
        rooms.ways.push_back(*way);
    }
    rooms.rooms.push_back(RoomSpace{*to, pair.room.size, pair.Behind()});
    const Math::Vec3& size = pair.shell.size;
    rooms.shells.push_back(ShellBox{SceneEntity(shell.id), P::Cuboid{size * 0.5F},
                                    P::Pose{out.translation + Math::Rotate(out.rotation, Math::Vec3{0.0F, 0.5F * size.y, -0.5F * size.z}), out.rotation}});
    return std::nullopt;
}

// The shells and the rooms of the whole file, paired and each checked against the other, the map and the other rooms.
std::optional<SceneFault> LinkPortals(SceneContent& scene, const SceneSite& site) {
    std::vector<Pair> pairs;
    for (std::size_t i = 0; i < scene.objects.size(); ++i) {
        const auto* shell = std::any_cast<PortalShell>(&scene.objects[i].data.read);
        if (shell == nullptr) continue;
        const auto named = std::find_if(scene.objects.begin(), scene.objects.end(), [&](const SceneObject& object) { return object.id == shell->to; });
        const auto* room = named != scene.objects.end() ? std::any_cast<PortalRoom>(&named->data.read) : nullptr;
        if (room == nullptr) return Fault(i, "to " + std::to_string(shell->to) + " is no portal room of this scene");
        const auto roomAt = static_cast<std::size_t>(named - scene.objects.begin());
        const auto taken = std::find_if(pairs.begin(), pairs.end(), [&](const Pair& pair) { return pair.roomAt == roomAt; });
        if (taken != pairs.end()) {
            return Fault(i, "to " + std::to_string(shell->to) + " is the room another shell leads into (" +
                                std::to_string(scene.objects[taken->shellAt].id) + ")");
        }
        if (auto wrong = WrongOpening(*shell, *room, site.player)) return Fault(i, std::move(*wrong));
        pairs.push_back(Pair{roomAt, i, *room, *shell});
    }
    for (std::size_t i = 0; i < scene.objects.size(); ++i) {
        if (std::any_cast<PortalRoom>(&scene.objects[i].data.read) == nullptr) continue;
        if (std::none_of(pairs.begin(), pairs.end(), [&](const Pair& pair) { return pair.roomAt == i; })) return Fault(i, "no portal shell leads into it");
    }
    for (const Pair& pair : pairs) {
        if (auto wrong = WrongPlace(pair, pairs, site.arena)) return Fault(pair.roomAt, std::move(*wrong));
    }
    for (const Pair& pair : pairs) {
        if (auto wrong = Join(scene, pair)) return wrong;
    }
    return std::nullopt;
}

} // namespace

SceneKind PortalShellsKind() {
    SceneKind kind;
    kind.name = kPortalShellsKind;
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadShell;
    // Both kinds': a room without a shell is found by it too.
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
