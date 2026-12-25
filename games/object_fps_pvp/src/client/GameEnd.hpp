#pragma once

// How a game ends in the game screen's Frame World, and what the player's save is written then: the single player's
// settlement, multiplayer's entry, hand-in, receipt, outcome and leave, and the way back to the screen the game came from.
// What each System does and when: ClientWorld.hpp (LeaveOnEnd, StashRefusedEntries .. WriteDeathsOnLeave).

#include "client/GameOrigin.hpp"
#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <cstdint>
#include <string>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;
namespace WT = GYO::Engine::WorldTime;

// The hand-in of a multiplayer game, as the Frame World follows it: whether the first send was asked (the save's entry
// written before it), when the first and the last were asked (RealTime), how many were asked (the Sim World sends one
// for each), whether this connection's receipt came (no more sends), and whether the game was settled or its deaths
// written (once).
struct HandInState final {
    static constexpr bool kInSummary = false;
    bool sent = false;
    WT::Nanoseconds firstSent = 0;
    WT::Nanoseconds lastSent = 0;
    std::uint64_t sends = 0;
    bool answered = false;
    bool settled = false;
    bool deathsWritten = false;
};

// The menu's leave of a multiplayer game (disconnect-keep-seat declaration 4.11): whether it began (the save written),
// when its first and last LeaveMatch were asked (RealTime) and how many, and why the save could not be written (the
// player stays in the game then).
struct LeaveState final {
    static constexpr bool kInSummary = false;
    bool started = false;
    WT::Nanoseconds firstSent = 0;
    WT::Nanoseconds lastSent = 0;
    std::uint64_t sends = 0;
    std::string problem;
};

// What the player reads for a content mismatch (world::ContentMismatch says what differs; the words are the Client's).
[[nodiscard]] std::string MismatchText(const PW::ContentMismatch& mismatch);

// Single player: the pause's way out in the player's words, as Evacuate takes it: back to the room (the lobby, come from a
// multiplayer game) from the leg the expedition starts over at (a safehouse); the round given up where the arena has an
// extraction point; the evacuation otherwise.
[[nodiscard]] std::string SoloWayOut(const GameOrigin& origin);

// Frame World: the types (in every screen, with the other Frame types); the Systems (the game screen); and what its
// prepare function puts (what the game was entered with, change's: the list, the entry and the deaths so far).
void RegisterGameEndTypes(O::WorldSetup& setup);
void BuildGameEnd(O::WorldSetup& setup);
void PrepareGameEnd(K::World& world, const ScreenChange& change);

} // namespace object_fps_pvp::client
