#pragma once

// How the game's Systems are mounted: the core's (world/PvpWorld.cpp), the interaction's, the items' on the ground and
// the scene kinds' (world/SceneKinds.hpp), and the Match's saves. A System outside the core is registered in every World
// with no condition of its own: it works on the entities its Queries find, and on an arena without them it finds none
// (map-is-map declaration 3.3; Bevy and Unity Entities run a System whose Query is empty as a System with nothing to do).

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;

// The core's Systems another System runs after.
struct MovePlayersSystem final {
    static constexpr std::string_view kName = "MovePlayers";
};
struct UseWeaponsSystem final {
    static constexpr std::string_view kName = "UseWeapons";
};
struct UseItemsSystem final {
    static constexpr std::string_view kName = "UseItems";
};
struct RespawnPlayersSystem final {
    static constexpr std::string_view kName = "RespawnPlayers";
};
struct JudgeShotsSystem final {
    static constexpr std::string_view kName = "JudgeShots";
};
struct MoveItemsSystem final {
    static constexpr std::string_view kName = "MoveItems";
};

// Whether the World being built is an end of a net (a Match or a Client: it has the net Module's NetWorldOptions); a
// Local World is not.
[[nodiscard]] bool Networked(const O::WorldSetup& setup);

// A System of the fixed schedule, in the stage, after the named Systems; onServer: mounted with the net Module's
// net.OnServer (a System of the authority alone on a networked end; a Local World is the authority itself and mounts
// it without: pass Networked(setup)).
[[nodiscard]] K::SystemOptions FixedSystem(std::string name, std::string stage, std::vector<K::OrderTarget> after = {},
                                           bool onServer = false);

// A System of the frame schedule, in the stage; with a condition, under it.
[[nodiscard]] K::SystemOptions FrameSystem(std::string name, std::string stage);
[[nodiscard]] K::SystemOptions FrameSystem(std::string name, std::string stage, K::ConditionRef condition);

} // namespace object_fps_pvp::world
