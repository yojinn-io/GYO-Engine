#include "object_fps_pvp/world/SceneKinds.hpp"

#include "object_fps_pvp/world/Areas.hpp"
#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
#include "object_fps_pvp/world/PlacedSounds.hpp"
#include "object_fps_pvp/world/PortalScene.hpp"
#include "object_fps_pvp/world/Props.hpp"
#include "object_fps_pvp/world/SoundAreas.hpp"
#include "object_fps_pvp/world/Targets.hpp"
#include "world/Placeables.hpp"

#include <utility>

namespace object_fps_pvp::world {

void MakeOnOff(SceneKind& kind, OnOffWords words) {
    kind.onOff = true;
    kind.starts = std::move(words.starts);
    kind.events.insert(kind.events.begin(), {std::move(words.turnedOn), std::move(words.turnedOff)});
    kind.actions.insert(kind.actions.begin(), {std::move(words.toggle), std::move(words.turnOn), std::move(words.turnOff)});
}

const KindEvent& UsedEvent() {
    static const KindEvent used{"used", {"使われた", "Used"}};
    return used;
}

const std::vector<GameKind>& GameKinds() {
    static const std::vector<GameKind> kinds{
        {DoorsKind(), PlaceableDoor()},         {TargetsKind(), PlaceableTarget()}, {PickupsKind(), PlaceablePickup()},
        {MerchantsKind(), PlaceableMerchant()}, {StashKind(), PlaceableStash()},    {DeployKind(), PlaceableDeploy()},
        {ExtractsKind(), PlaceableExtract()},   {ChestsKind(), PlaceableChest()},   {MonstersKind(), PlaceableMonster()},
        {PortalShellsKind(), PlaceablePortalShell()}, {PortalRoomsKind(), PlaceablePortalRoom()},
        {SwitchesKind(), PlaceableSwitch()},    {AreasKind(), PlaceableArea()},
        {SoundsKind(), PlaceableSound()},       {SoundAreasKind(), PlaceableSoundArea()},
        {PropsKind(), PlaceableProp()},
    };
    return kinds;
}

const std::vector<SceneKind>& SceneKinds() {
    static const std::vector<SceneKind> kinds = [] {
        std::vector<SceneKind> scene;
        for (const GameKind& kind : GameKinds()) scene.push_back(kind.scene);
        return scene;
    }();
    return kinds;
}

} // namespace object_fps_pvp::world
