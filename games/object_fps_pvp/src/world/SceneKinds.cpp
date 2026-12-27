#include "object_fps_pvp/world/SceneKinds.hpp"

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
#include "object_fps_pvp/world/PortalScene.hpp"
#include "object_fps_pvp/world/Targets.hpp"

namespace object_fps_pvp::world {

const std::vector<SceneKind>& SceneKinds() {
    static const std::vector<SceneKind> kinds{DoorsKind(),     TargetsKind(), PickupsKind(), MerchantsKind(),
                                              StashKind(), DeployKind(),  ExtractsKind(), ChestsKind(),
                                              MonstersKind(), PortalShellsKind(), PortalRoomsKind()};
    return kinds;
}

} // namespace object_fps_pvp::world
