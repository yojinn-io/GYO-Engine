#pragma once

// Where the game's Systems outside the core's own registration run (the interaction, the items on the ground, and the
// scene kinds' Systems: world/SceneKinds.hpp). Each is registered in every World, with no condition of its own: it
// works on the entities its Queries find, and on an arena without them it finds none (map-is-map declaration 3.3; Bevy
// and Unity Entities run a System whose Query is empty as a System with nothing to do).

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;

// The core's Systems another System may run after (by name).
inline constexpr const char* kRespawnPlayers = "RespawnPlayers";
inline constexpr const char* kJudgeShots = "JudgeShots";

// Where a System runs: a stage of the fixed or the frame schedule, after the named Systems; authority: on a networked
// end only the server runs it (net's OnServer; a Local World is the authority and runs it).
struct SystemMount final {
    std::string_view schedule{};
    std::string_view stage{};
    std::vector<std::string> after{};
    bool authority = false;
};

// The options of such a System: its one mount.
[[nodiscard]] K::SystemOptions GameSystem(const O::WorldSetup& setup, std::string name, SystemMount mount);

} // namespace object_fps_pvp::world
