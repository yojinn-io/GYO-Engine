#include "client/PortalRoomsView.hpp"

#include "client/BoxModel.hpp"
#include "client/FrameEntities.hpp"
#include "client/SceneLight.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/world/PortalScene.hpp"

#include "engine/image/ImageData.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/portal/Portal.hpp"
#include "engine/portal_view/PortalViewModule.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace IM = GYO::Engine::Image;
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

// Behind the picture in a doorway, past what portal_view wants empty: what is seen there by a camera the picture is not
// made for (the departure's cutscene's, another doorway's), and by the world camera in the frame the picture is made in.
Math::Aabb PanelOf(const PW::PortalShell& shell) {
    constexpr float kFront = 0.25F;
    constexpr float kThick = 0.05F;
    static_assert(kFront > PV::kOrdinaryWithin && kFront > PV::PortalViewer{}.surfaceDepth);
    const float side = 0.5F * shell.size.x - PW::kPortalWall;
    return {{-side, 0.0F, -kFront - kThick}, {side, shell.size.y - PW::kPortalWall, -kFront}};
}

// One end of a doorway: its walls as one mesh, each box in one of the colours, and its portal, which leads to the other.
void PutEnd(K::World& world, const K::EntityId entity, const T::Transform& door, const PT::Portal& portal, const std::span<const PaintedBox> walls,
            const std::span<const Math::Vec3> colors) {
    std::vector<std::uint8_t> pixels;
    for (const Math::Vec3& color : colors) {
        for (const float part : {color.x, color.y, color.z}) pixels.push_back(static_cast<std::uint8_t>(std::lround(part * 255.0F)));
        pixels.push_back(255);
    }
    R::Mesh3d mesh;
    mesh.model = BoxesModel(walls, colors.size());
    mesh.image = std::make_shared<const IM::ImageData>(static_cast<std::uint32_t>(colors.size()), 1U, IM::ColorSpace::Srgb, std::move(pixels));
    // Each box is one pixel of its picture.
    mesh.filter = R::TextureFilter::Nearest;
    // A World's own insert takes no hook: the GlobalTransform mesh_render draws by is put with the Transform.
    world.Insert(entity, door);
    world.Insert(entity, T::GlobalTransform{T::ToMatrix(door)});
    world.Insert(entity, portal);
    world.Insert(entity, MaterialOf(*world.Resource<SceneLight>(), mesh));
    world.Insert(entity, std::move(mesh));
}

void PutPair(K::World& world, const PW::LinkedPortal& pair) {
    const auto portalTo = [&](const K::EntityId other) { return PT::Portal{other, pair.shell.opening.width, pair.shell.opening.height}; };
    std::vector<PaintedBox> shell{{PanelOf(pair.shell), 0}};
    for (const Math::Aabb& wall : PW::ShellWalls(pair.shell)) shell.push_back({wall, 0});
    PutEnd(world, pair.shellEntity, pair.shellDoor, portalTo(pair.roomEntity), shell, std::vector{pair.shell.color});

    const PW::RoomWalls walls = PW::RoomWallsOf(pair.room, pair.shell);
    std::vector<PaintedBox> room{{PanelOf(pair.shell), 0}, {walls.floor, 1}, {walls.ceiling, 2}};
    for (const Math::Aabb& wall : walls.sides) room.push_back({wall, 3});
    PutEnd(world, pair.roomEntity, pair.roomDoor, portalTo(pair.shellEntity), room,
           std::vector{pair.shell.color, pair.room.floorColor, pair.room.ceilingColor, pair.room.wallColor});
}

// Frame World, Main/First: the cameras portal_view made since the last frame, before one of them first draws, and before
// the Systems that go by what a camera has (LightCameras, FollowPicture).
K::SystemResult DressPortalCameras(K::Res<PortalRoomsDrawn> drawn, K::Res<SceneLight> light,
                                   K::Query<K::Read<PV::PortalCamera>, K::Added<PV::PortalCamera>> cameras,
                                   K::CommandsFor<K::Inserts<LitCamera, R::DepthPrepass, R::Skybox>, K::Removes<>> commands) {
    cameras.ForEach([&](const K::EntityId camera, const PV::PortalCamera& made) {
        if (light->light) {
            commands.Insert(camera, LitCamera{});
            // As the world camera's.
            commands.Insert(camera, R::DepthPrepass{});
        }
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

void PreparePortalRooms(K::World& world, const PW::SceneContent& scene, const std::optional<R::Skybox>& sky) {
    const std::vector<PW::LinkedPortal> pairs = PW::PortalsOf(scene);
    PortalRoomsDrawn drawn{.sky = sky, .rooms = {}};
    for (const PW::LinkedPortal& pair : pairs) {
        PutPair(world, pair);
        drawn.rooms.push_back(pair.roomEntity);
    }
    world.SetResource(std::move(drawn));
    if (pairs.empty()) return;
    PV::PortalViewer viewer;
    viewer.layers = 1U << kWorldLayer;
    viewer.surfaceLayer = 1U << kPortalLayer;
    world.Insert(kCamera, viewer);
}

} // namespace object_fps_pvp::client
