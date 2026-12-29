#include "client/PortalRoomsView.hpp"

#include "client/BoxModel.hpp"
#include "client/FrameEntities.hpp"
#include "client/SceneLight.hpp"
#include "client/SystemMounts.hpp"

#include "engine/math/geometry/Aabb.hpp"
#include "engine/portal/Portal.hpp"
#include "engine/portal_view/PortalViewModule.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace PT = GYO::Engine::Portal;
namespace PV = GYO::Engine::PortalView;
namespace PW = object_fps_pvp::world;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

namespace {

// What the cameras of the doorways are given.
struct PortalRoomsDrawn final {
    static constexpr bool kInSummary = false;
    std::optional<R::Skybox> sky;
    // The rooms' entities: a doorway's camera looks out of the arena's end when the doorway is a room's.
    std::vector<K::EntityId> rooms;
};

// The world camera's sight through the doorways.
constexpr PV::PortalViewer kSight{.layers = 1U << kWorldLayer, .surfaceLayer = 1U << kPortalLayer};

// Behind the picture in a doorway, past what portal_view wants empty: what is seen there by a camera the picture is not
// made for (the departure's cutscene's, another doorway's), and by the world camera in the frame the picture is made in.
Math::Aabb PanelOf(const PW::PortalShell& shell) {
    constexpr float kFront = 0.25F;
    constexpr float kThick = 0.05F;
    static_assert(kFront > PV::kOrdinaryWithin && kFront > kSight.surfaceDepth);
    const float side = 0.5F * shell.size.x - PW::kPortalWall;
    return {{-side, 0.0F, -kFront - kThick}, {side, shell.size.y - PW::kPortalWall, -kFront}};
}

// One end of a doorway: its walls and its portal, which leads to the other.
void PutEnd(K::World& world, const K::EntityId entity, const T::Transform& door, const PT::Portal& portal, const std::vector<PaintedBox>& walls) {
    R::Mesh3d mesh = PaintedBoxes(walls);
    // A World's own insert takes no hook: the GlobalTransform mesh_render draws by is put with the Transform.
    world.Insert(entity, door);
    world.Insert(entity, T::GlobalTransform{T::ToMatrix(door)});
    world.Insert(entity, portal);
    world.Insert(entity, MaterialOf(*world.Resource<SceneLight>(), mesh));
    world.Insert(entity, std::move(mesh));
}

void PutPair(K::World& world, const PW::LinkedPortal& pair) {
    const auto portalTo = [&](const K::EntityId other) { return PT::Portal{other, pair.shell.opening.width, pair.shell.opening.height}; };
    const PaintedBox panel{PanelOf(pair.shell), pair.shell.color};
    std::vector<PaintedBox> shell{panel};
    for (const Math::Aabb& wall : PW::ShellWalls(pair.shell)) shell.push_back({wall, pair.shell.color});
    PutEnd(world, pair.shellEntity, pair.shellDoor, portalTo(pair.roomEntity), shell);

    const PW::RoomWalls walls = PW::RoomWallsOf(pair.room, pair.shell);
    std::vector<PaintedBox> room{panel, {walls.floor, pair.room.floorColor}, {walls.ceiling, pair.room.ceilingColor}};
    for (const Math::Aabb& wall : walls.sides) room.push_back({wall, pair.room.wallColor});
    PutEnd(world, pair.roomEntity, pair.roomDoor, portalTo(pair.shellEntity), room);
}

// Frame World, Main/First: the cameras portal_view made since the last frame, before one of them first draws, and before
// the Systems that go by what a camera has (LightCameras, FollowPicture).
K::SystemResult DressPortalCameras(K::Res<PortalRoomsDrawn> drawn, K::Res<SceneLight> light,
                                   K::Query<K::Read<PV::PortalCamera>, K::Added<PV::PortalCamera>> cameras,
                                   K::CommandsFor<K::Inserts<LitCamera, R::DepthPrepass, R::Skybox>, K::Removes<>> commands) {
    cameras.ForEach([&](const K::EntityId camera, const PV::PortalCamera& made) {
        if (!light->looks.empty()) LightWholeView([&](auto component) { commands.Insert(camera, std::move(component)); });
        // Into a room no sky is seen: it is closed.
        if (drawn->sky && std::ranges::find(drawn->rooms, made.portal) != drawn->rooms.end()) commands.Insert(camera, *drawn->sky);
    });
    return {};
}

} // namespace

void RegisterPortalRoomsViewTypes(O::WorldSetup& setup) { setup.Registrar().Resource<PortalRoomsDrawn>({.name = "object_fps_pvp.PortalRoomsDrawn"}); }

void BuildPortalRoomsView(O::WorldSetup& setup) {
    setup.Registrar().AddSystem<&DressPortalCameras>(InFrame("object_fps_pvp.DressPortalCameras", O::DefaultSchedules::first));
}

void PreparePortalRooms(K::World& world, const std::vector<PW::LinkedPortal>& pairs, const std::optional<R::Skybox>& sky) {
    PortalRoomsDrawn drawn{.sky = sky, .rooms = {}};
    for (const PW::LinkedPortal& pair : pairs) {
        PutPair(world, pair);
        drawn.rooms.push_back(pair.roomEntity);
    }
    world.SetResource(std::move(drawn));
    if (!pairs.empty()) world.Insert(kCamera, kSight);
}

} // namespace object_fps_pvp::client
