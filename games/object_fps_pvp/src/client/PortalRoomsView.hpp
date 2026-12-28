#pragma once

// What the Client shows of a scene's portal shells and their rooms (portal-declaration section 6.2): both drawn as the
// walls the World has (world/PortalScene.hpp), each doorway a portal of the Frame World, and the world camera a viewer of
// them (portal_view), which shows in a doorway what is on its other side. Neither moves: they are put once, in the game
// screen's prepare. A scene without them puts no portal and no viewer, and its cameras are what they were.
//
//   prepare      PreparePortalRooms  the walls, the portals and the viewer
//   Main/First   DressPortalCameras  a doorway's camera shows the arena as the world camera does: its light, its sky

#include "object_fps_pvp/world/PortalScene.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"

#include <optional>
#include <vector>

namespace object_fps_pvp::client {

// The types (in every screen, with the other Frame types); and the game screen's System.
void RegisterPortalRoomsViewTypes(GYO::Engine::Orchestration::WorldSetup& setup);
void BuildPortalRoomsView(GYO::Engine::Orchestration::WorldSetup& setup);

// In the game screen's prepare, after PrepareSceneLight and the world camera: the scene's shells and rooms. sky: the arena's (none: it has none).
void PreparePortalRooms(GYO::Kernel::World& world, const std::vector<world::LinkedPortal>& pairs,
                        const std::optional<GYO::Engine::Render::Skybox>& sky);

} // namespace object_fps_pvp::client
