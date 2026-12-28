#include "object_fps_pvp/world/Doors.hpp"

#include "object_fps_pvp/world/Sight.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "world/FieldTable.hpp"
#include "world/Placeables.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/physics_3d/Shapes.hpp"

#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

void HashValue(K::Hasher& h, const DoorState& v) { HashValue(h, v.open); }

void HashValue(K::Hasher& h, const DoorShape& v) {
    for (const float value : {v.hinge.x, v.hinge.y, v.hinge.z, v.yaw, v.width, v.height, v.thickness, v.swing}) HashValue(h, value);
}

P::Cuboid DoorLeaf(const DoorShape& shape) { return P::Cuboid{{0.5F * shape.width, 0.5F * shape.height, 0.5F * shape.thickness}}; }

Math::Quaternion DoorTurn(const DoorShape& shape, const float turned) {
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection) and +X to the body's right
    // (sim::ComputePlanarInput's right axis).
    return Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, shape.yaw + shape.swing * turned);
}

T::Transform DoorLeafPose(const DoorShape& shape, const float turned) {
    const Math::Quaternion turn = DoorTurn(shape, turned);
    T::Transform pose;
    pose.translation = shape.hinge + Math::Rotate(turn, Math::Vec3{0.5F * shape.width, 0.5F * shape.height, 0.0F});
    pose.rotation = turn;
    return pose;
}

T::Transform DoorPose(const DoorShape& shape, const bool open) { return DoorLeafPose(shape, open ? 1.0F : 0.0F); }

namespace {

N::Codec<DoorState> DoorStateCodec() {
    return {[](N::NetWriter& w, const DoorState& v) { w.Value(v.open); },
            [](N::NetReader& r, DoorState& v) { return r.Value(v.open) && v.open <= 1; }, 1};
}

// Both ends, FixedUpdate/First: each door stands as its state says (a Client's door it receives nothing for keeps the
// pose it had).
K::SystemResult PoseDoors(K::Query<K::Read<DoorState>, K::Read<DoorShape>, K::Write<T::Transform>> doors) {
    doors.ForEach([](K::EntityId, const DoorState& state, const DoorShape& shape, K::Mut<T::Transform> transform) {
        const T::Transform pose = DoorPose(shape, state.open != 0);
        if (!(transform.Read() == pose)) transform.Get() = pose;
    });
    return {};
}

// The authority, FixedUpdate/PostUpdate after JudgeInteractions: each Interacted whose target is a door turns it, in
// the messages' order (two players at one door in one step turn it twice), unless the door's new pose would meet a
// living player's standing body (as a spawn is free, SpawnFree).
K::SystemResult OperateDoors(K::MessageReader<Interacted> interacted, K::Query<K::Write<DoorState>, K::Read<DoorShape>> doors,
                             K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<CharacterKindId>> players, K::Res<GameRules> rules) {
    for (const Interacted* used : interacted.Read()) {
        if (!doors.Contains(used->target)) continue;
        auto state = doors.GetMut<DoorState>(used->target);
        const DoorShape& shape = *doors.Get<DoorShape>(used->target);
        const bool open = state->open == 0;
        const T::Transform turned = DoorPose(shape, open);
        const P::Shape leaf{DoorLeaf(shape)};
        bool blocked = false;
        for (const K::EntityId id : players.Entities()) {
            if (players.Get<PlayerCombat>(id)->life != sim::LifeState::Alive) continue;
            const sim::BodySize& size = KindOf(*rules, *players.Get<CharacterKindId>(id)).bodySize;
            auto contact = P::FindContact(P::Shape{BodyCapsule(size, *players.Get<PlayerBody>(id))}, P::Pose{}, leaf,
                                          P::Pose{turned.translation, turned.rotation}, 0.0F);
            if (!contact) {
                return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a door's turn failed: " + contact.error().message));
            }
            blocked = contact->has_value();
            if (blocked) break;
        }
        if (!blocked) state->open = open ? 1 : 0;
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
    bool open = false;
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
            .Angle("yaw", &DoorFields::yaw, {"向き", "Direction"}, {.initial = 0.0})
            .Number("width", &DoorFields::width, {"幅", "Width"}, {.range = {.above = 0.0}, .initial = 1.0, .unit = "m"})
            .Number("height", &DoorFields::height, {"高さ", "Height"}, {.range = {.above = 0.0}, .initial = 2.1, .unit = "m"})
            .Number("thickness", &DoorFields::thickness, {"厚さ", "Thickness"}, {.range = {.above = 0.0}, .initial = 0.1, .unit = "m"})
            .Angle("swing", &DoorFields::swing, {"開く角度", "Opening angle"},
                   {.range = {.min = -pi, .max = pi, .nonzero = true},
                    .initial = 1.5707963,
                    .refusal = "swing is not 0 < |swing| <= pi",
                    .help = Words{"マイナスなら反対側に開きます", "Negative: opens the other way"}})
            .Boolean("open", &DoorFields::open, {"最初から開いている", "Starts open"}, false)
            .Color("color", &DoorFields::color, {"色", "Color"}, {0.55, 0.35, 0.2})
            .Number("reach", &DoorFields::reach, {"操作できる距離", "Use distance"},
                    {.range = {.above = 0.0}, .unit = "m", .help = Words{"未入力なら、ルールの距離を使います", "If empty, the distance in the rules is used"}});
    return table;
}

std::optional<SceneData> ReadDoor(const Json::ObjectView& data, const SceneTables& tables, std::string& error) {
    DoorFields read;
    try {
        read = DoorTable().Read(data, tables, "a door");
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    const DoorShape shape{.hinge = read.hinge,
                          .yaw = read.yaw,
                          .width = read.width,
                          .height = read.height,
                          .thickness = read.thickness,
                          .swing = read.swing,
                          .color = read.color};
    const DoorState state{static_cast<std::uint8_t>(read.open ? 1 : 0)};
    std::optional<InteractionReach> reach;
    if (read.reach) reach = InteractionReach{*read.reach};
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.door/1"));
    HashValue(h, shape);
    HashValue(h, state);
    // A door with its own reach hashes it after a mark; one without hashes as before.
    if (reach) {
        HashValue(h, std::string("reach"));
        HashValue(h, *reach);
    }
    return SceneData{Digest64(h), [shape, state, reach](K::World& world, const K::EntityId entity) {
                         if (reach) world.Insert(entity, *reach);
                         world.Insert(entity, state);
                         world.Insert(entity, shape);
                         world.Insert(entity, Interactable{});
                         world.Insert(entity, P::Collider{P::Shape{DoorLeaf(shape)}});
                         world.Insert(entity, DoorPose(shape, state.open != 0));
                     }};
}

} // namespace

Placeable PlaceableDoor() {
    return {.kind = kDoorsKind,
            .label = {"扉", "Door"},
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
    kind.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<DoorShape>({.name = "DoorShape"});
        A::AuthorityEntry(setup).Component<DoorState>("DoorState");
        if (Networked(setup)) N::NetEntry(setup).Replicate<DoorState>("DoorState", DoorStateCodec());
        r.AddSystem<&PoseDoors>(
            FixedSystem("PoseDoors", std::string(O::DefaultSchedules::first)));
        r.AddSystem<&OperateDoors>(FixedSystem("OperateDoors", std::string(O::DefaultSchedules::postUpdate), {JudgeInteractionsSystem{}}, Networked(setup)));
    };
    kind.readScene = &ReadDoor;
    return kind;
}

} // namespace object_fps_pvp::world
