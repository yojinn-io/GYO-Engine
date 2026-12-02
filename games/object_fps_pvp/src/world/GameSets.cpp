#include "object_fps_pvp/world/GameplaySets.hpp"

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
#include "object_fps_pvp/world/Targets.hpp"

namespace object_fps_pvp::world {

const std::vector<GameplaySet>& GameSets() {
    // The core PvP is the game without sets. W1, G6 and PV3 add theirs here.
    static const std::vector<GameplaySet> sets{InteractionSet(), DoorsSet(), TargetsSet(), PickupsSet()};
    return sets;
}

} // namespace object_fps_pvp::world
