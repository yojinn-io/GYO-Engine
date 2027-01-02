#include "object_fps_pvp/world/Doors.hpp"

#include "object_fps_pvp/world/Sight.hpp"

#include "object_fps_pvp/world/Bindings.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/OnOff.hpp"
#include "world/SceneFields.hpp"
#include "world/Placeables.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/physics_3d/Shapes.hpp"

#include <cmath>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

void HashValue(K::Hasher& h, const DoorShape& v) {
    for (const float value : {v.hinge.x, v.hinge.y, v.hinge.z, v.yaw, v.width, v.height, v.thickness, v.swing}) HashValue(h, value);
}

P::Cuboid DoorLeaf(const DoorShape& shape) { return P::Cuboid{{0.5F * shape.width, 0.5F * shape.height, 0.5F * shape.thickness}}; }

namespace {

float DoorYaw(const DoorShape& shape, const float turned) { return shape.yaw + shape.swing * turned; }

// The leaf's middle, from its hinge.
Math::Vec3 LeafMiddle(const DoorShape& shape) { return {0.5F * shape.width, 0.5F * shape.height, 0.0F}; }

} // namespace

Math::Quaternion DoorTurn(const DoorShape& shape, const float turned) {
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection) and +X to the body's right
    // (sim::ComputePlanarInput's right axis).
    return Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, DoorYaw(shape, turned));
}

T::Transform DoorLeafPose(const DoorShape& shape, const float turned) {
    const Math::Quaternion turn = DoorTurn(shape, turned);
    T::Transform pose;
    pose.translation = shape.hinge + Math::Rotate(turn, LeafMiddle(shape));
    pose.rotation = turn;
    return pose;
}

T::Transform DoorPose(const DoorShape& shape, const bool open) { return DoorLeafPose(shape, open ? 1.0F : 0.0F); }

namespace {

// Both ends, FixedUpdate/First: each door stands as its state says (a Client's door it receives nothing for keeps the
// pose it had).
K::SystemResult PoseDoors(K::Query<K::Read<OnOffState>, K::Read<DoorShape>, K::Write<T::Transform>> doors) {
    doors.ForEach([](K::EntityId, const OnOffState& state, const DoorShape& shape, K::Mut<T::Transform> transform) {
        const T::Transform pose = DoorPose(shape, state.on != 0);
        if (!(transform.Read() == pose)) transform.Get() = pose;
    });
    return {};
}

using DoorBodies = K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<CharacterKindId>>;

// Whether the door's pose would meet a living player's standing body (as a spawn is free, SpawnFree).
Base::Result<bool, K::KernelError> InTheWay(const DoorBodies& players, const GameRules& rules, const DoorShape& shape, const bool open) {
    const T::Transform turned = DoorPose(shape, open);
    const P::Shape leaf{DoorLeaf(shape)};
    for (const K::EntityId id : players.Entities()) {
        if (players.Get<PlayerCombat>(id)->life != sim::LifeState::Alive) continue;
        const sim::BodySize& size = KindOf(rules, *players.Get<CharacterKindId>(id)).bodySize;
        // Every door is asked in every step: one farther from the hinge than the leaf reaches is told at once.
        const Math::Vec3 away = players.Get<PlayerBody>(id)->feet - shape.hinge;
        if (std::hypot(away.x, away.z) > shape.width + shape.thickness + size.radius) continue;
        auto contact = P::FindContact(P::Shape{BodyCapsule(size, *players.Get<PlayerBody>(id))}, P::Pose{}, leaf,
                                      P::Pose{turned.translation, turned.rotation}, 0.0F);
        if (!contact) return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a door's turn failed: " + contact.error().message));
        if (contact->has_value()) return true;
    }
    return false;
}

K::SystemResult HoldDoors(K::Query<K::Read<OnOffState>, K::Read<DoorShape>, K::Write<OnOffHeld>> doors, DoorBodies players, K::Res<GameRules> rules) {
    for (const K::EntityId door : doors.Entities()) {
        auto blocked = InTheWay(players, *rules, *doors.Get<DoorShape>(door), doors.Get<OnOffState>(door)->on == 0);
        if (!blocked) return Base::Err(std::move(blocked).error());
        if (doors.Get<OnOffHeld>(door)->held != *blocked) doors.GetMut<OnOffHeld>(door)->held = *blocked;
    }
    return {};
}

// A door's data; an optional reach (metres from the eye; none: the interaction rules').
struct DoorFields final {
    Math::Vec3 hinge{};
    float yaw = 0.0F;
    float width = 0.0F;
    float height = 0.0F;
    float thickness = 0.0F;
    float swing = 0.0F;
    std::optional<bool> open;
    Math::Vec3 color{};
    std::optional<float> reach;
};

const FieldTable<DoorFields>& DoorTable() {
    // The seven digits of pi whose float is pi's (a double pi written whole reads back as another number).
    constexpr double pi = 3.1415927;
    static_assert(static_cast<float>(pi) == std::numbers::pi_v<float>);
    static const FieldTable<DoorFields> table =
        FieldTable<DoorFields>()
            .Position("hinge", &DoorFields::hinge, {"蝶番の位置", "Hinge position"})
            .Angle("yaw", &DoorFields::yaw, {"向き", "Direction"}, {.initial = 0.0, .step = kYawStep})
            .Number("width", &DoorFields::width, {"幅", "Width"}, {.range = {.above = 0.0}, .initial = 1.0, .unit = "m"})
            .Number("height", &DoorFields::height, {"高さ", "Height"}, {.range = {.above = 0.0}, .initial = 2.1, .unit = "m"})
            .Number("thickness", &DoorFields::thickness, {"厚さ", "Thickness"}, {.range = {.above = 0.0}, .initial = 0.1, .unit = "m"})
            .Angle("swing", &DoorFields::swing, {"開く角度", "Opening angle"},
                   {.range = {.min = -pi, .max = pi, .nonzero = true},
                    .initial = 1.5707963,
                    .refusal = "is not 0 < |swing| <= pi",
                    .help = Words{"マイナスなら反対側に開きます", "Negative: opens the other way"}})
            .Boolean("open", &DoorFields::open, {"最初から開いている", "Starts open"}, false)
            .Color("color", &DoorFields::color, {"色", "Color"}, {0.55, 0.35, 0.2})
            .Number("reach", &DoorFields::reach, {"操作できる距離", "Use distance"},
                    {.range = {.above = 0.0}, .unit = "m", .help = Words{"未入力なら、ルールの距離を使います", "If empty, the distance in the rules is used"}});
    return table;
}

SceneData DoorObject(const DoorFields& read) {
    const DoorShape shape{.hinge = read.hinge,
                          .yaw = read.yaw,
                          .width = read.width,
                          .height = read.height,
                          .thickness = read.thickness,
                          .swing = read.swing,
                          .color = read.color};
    std::optional<InteractionReach> reach;
    if (read.reach) reach = InteractionReach{*read.reach};
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.door/1"));
    HashValue(h, shape);
    HashValue(h, read.open.value_or(false));
    // A door with its own reach hashes it after a mark; one without hashes as before.
    if (reach) {
        HashValue(h, std::string("reach"));
        HashValue(h, *reach);
    }
    SceneData data;
    data.digest = Digest64(h);
    data.startsOn = read.open;
    // Shut and open, whichever it starts as: a match turns it.
    data.solid = SolidBox({{shape.hinge, DoorYaw(shape, 0.0F)}, {shape.hinge, DoorYaw(shape, 1.0F)}}, LeafMiddle(shape), DoorLeaf(shape));
    data.put = [shape, reach](K::World& world, const K::EntityId entity) {
        if (reach) world.Insert(entity, *reach);
        world.Insert(entity, shape);
        world.Insert(entity, OnOffHeld{});
        world.Insert(entity, Interactable{});
        world.Insert(entity, P::Collider{P::Shape{DoorLeaf(shape)}});
        // The scene has put its state by now (PutScene): it may be another object's.
        world.Insert(entity, DoorPose(shape, world.Get<OnOffState>(entity)->on != 0));
    };
    return data;
}

std::optional<SceneData> ReadDoor(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(DoorTable(), data, tables, "a door", problem, &DoorObject);
}

} // namespace

Placeable PlaceableDoor() {
    return {.label = {"扉", "Door"},
            .icon = "door",
            .firstId = 1,
            .at = "hinge",
            .yaw = "yaw",
            .box = {.size = std::array<std::string, 3>{"width", "height", "thickness"}, .pivot = {0.0, 0.0, 0.5}, .color = "color"},
            .fields = DoorTable().Notes()};
}

SceneKind DoorsKind() {
    SceneKind kind;
    kind.name = kDoorsKind;
    kind.usable = true;
    // Open is on.
    MakeOnOff(kind, {.turnedOn = {"opened", {"開いた", "Opened"}},
                     .turnedOff = {"closed", {"閉まった", "Shut"}},
                     .toggle = {"toggle", {"開け閉めする", "Open or shut"}},
                     .turnOn = {"open", {"開ける", "Open"}},
                     .turnOff = {"close", {"閉める", "Shut"}},
                     .starts = "open"});
    kind.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<DoorShape>({.name = "DoorShape"});
        r.AddSystem<&PoseDoors>(
            FixedSystem("PoseDoors", std::string(O::DefaultSchedules::first)));
        K::SystemOptions hold = FixedSystem("HoldDoors", std::string(O::DefaultSchedules::postUpdate), {RunBindingsSystem{}}, Networked(setup));
        hold.mounts.front().before = {SettleOnOffSystem{}};
        r.AddSystem<&HoldDoors>(std::move(hold));
    };
    kind.readScene = &ReadDoor;
    return kind;
}

} // namespace object_fps_pvp::world
